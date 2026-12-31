#include "PathPreviewExport.hpp"

#include "GLCanvas3D.hpp"
#include "GUI_App.hpp"
#include "I18N.hpp"
#include "MainFrame.hpp"
#include "Mcp/AutomationRuntime.hpp"
#include "Mcp/McpPaths.hpp"
#include "Mcp/McpRecorder.hpp"
#include "Mcp/MkvOutput.hpp"
#include "Mcp/RecordingSettings.hpp"
#include "Mcp/RecordingSink.hpp"
#include "Mcp/VideoEncode.hpp"
#include "Mcp/VideoOverlay.hpp"
#include "NativeCommands.hpp"
#include "PathPreviewExportPlan.hpp"
#include "PathPreviewPlayer.hpp"
#include "RecordingDialog.hpp"
#include "Widgets/ProgressDialog.hpp"
#include "format.hpp"
#include "libslic3r/Utils.hpp"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <nlohmann/json.hpp>
#include <wx/defs.h>
#include <wx/image.h>
#include <wx/progdlg.h>
#include <wx/translation.h>
#include <wx/utils.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

namespace Slic3r {
namespace GUI {

namespace {

namespace fs = boost::filesystem;

constexpr int MaxVideoSide = 1920;
// Higher than a recording's default: these frames are encoded once more.
constexpr int JpegQuality = 90;
// Ten minutes of detailed frames go past the 4 GB a live recording stops at.
constexpr uint64_t MaxFileBytes = uint64_t(16) << 30;
// The reason the sink ends with when every frame was handed over.
constexpr const char* ExportedReason = "exported";

enum class Outcome { Saved, Cancelled, Interrupted, Failed };

// Draws the 3D view into `out`. While it cannot be drawn, such as with the window minimized, waits until it can.
Outcome capture(GLCanvas3D& canvas, const PathPreviewPlayer& player, ProgressDialog& dialog, int done, wxImage& out)
{
    for (;;) {
        // Drawing is on only here, so nothing redraws the view with its interface between two frames.
        canvas.enable_render(true);
        std::string err;
        const bool  drawn = canvas.render_and_capture(out, err, false);
        canvas.enable_render(false);
        if (drawn)
            return Outcome::Saved;
        if (!dialog.Update(done))
            return Outcome::Cancelled;
        if (player.export_interrupted())
            return Outcome::Interrupted;
        wxMilliSleep(50);
    }
}

// Writes the frames to `path`, which `owner` has reserved in `files`. On Saved the file is closed and listed as
// finished; otherwise it is deleted, and `error` says why when it Failed.
Outcome write_frames(GLCanvas3D&                                 canvas,
                     PathPreviewPlayer&                          player,
                     const PathPreviewExportPlan&                plan,
                     const fs::path&                             path,
                     const std::shared_ptr<Mcp::RecordingFiles>& files,
                     uint64_t                                    owner,
                     std::string&                                error)
{
    // Until the sink takes the reservation over, leaving here releases it.
    bool       reserved = true;
    ScopeGuard release([&]() {
        if (reserved)
            files->release(owner);
    });

    player.begin_export(plan);
    ScopeGuard restore([&]() {
        canvas.enable_render(true);
        player.end_export();
    });
    canvas.enable_render(false);

    const int total = plan.frames() + plan.hold_frames();
    // One more than the frames: reaching the maximum would close the dialog before the file is.
    ProgressDialog dialog(_L("Export toolpath playback"), _L("Drawing the frames..."), total + 1, wxGetApp().mainframe,
                          wxPD_APP_MODAL | wxPD_AUTO_HIDE | wxPD_CAN_ABORT);

    // Set once every frame was handed over. Without it the sink's last thread deletes the file.
    const auto                          complete = std::make_shared<std::atomic<bool>>(false);
    std::unique_ptr<Mcp::RecordingSink> sink;
    wxImage                             image;
    for (int i = 0; i < total; ++i) {
        // Past the plan's frames the last one is written again, to hold the finished print.
        if (i < plan.frames()) {
            if (!player.export_step())
                return Outcome::Interrupted;
            if (const Outcome drawn = capture(canvas, player, dialog, i, image); drawn != Outcome::Saved)
                return drawn;
        }

        if (!sink) {
            int w = 0, h = 0;
            std::tie(w, h) = Mcp::video_size(image.GetWidth(), image.GetHeight(), MaxVideoSide);
            auto output    = std::make_unique<Mcp::MkvOutput>();
            if (!output->open(Mcp::path_to_utf8(path), w, h, plan.fps(), error))
                return Outcome::Failed;
            Mcp::SinkOptions options;
            options.size_limit = MaxFileBytes;
            sink               = std::make_unique<Mcp::RecordingSink>(
                std::move(output),
                [w, h](const Mcp::SinkFrame& f) { return Mcp::render_frame(f.capture, f.overlay, w, h, JpegQuality); }, options,
                // On a sink thread, once the file is closed. Listed as finished, encoding may delete it.
                [files, owner, path, complete](const Mcp::SinkResult& r) {
                    if (*complete && r.ended == ExportedReason && r.error.empty() && r.failed == 0) {
                        files->add_finished(path);
                    } else {
                        boost::system::error_code ec;
                        fs::remove(path, ec);
                    }
                    files->release(owner);
                });
            reserved = false;
        }

        Mcp::SinkFrame frame;
        frame.ms      = plan.frame_ms(i);
        frame.capture = Mcp::RgbImage(image.GetWidth(), image.GetHeight());
        std::memcpy(frame.capture.pixels.data(), image.GetData(), frame.capture.pixels.size());
        // The sink drops a frame that doesn't fit its memory. An export keeps them all, so it waits for room.
        while (sink->charged() > Mcp::SinkOptions{}.budget_bytes / 2 && !sink->ending()) {
            if (!dialog.Update(i))
                return Outcome::Cancelled;
            wxMilliSleep(5);
        }
        if (!sink->push(std::move(frame))) {
            // It ended by itself: a write error or the size limit.
            sink->wait_finalized(std::chrono::seconds(10));
            const Mcp::SinkResult r = sink->result();
            error                   = r.error.empty() ? r.ended : r.error;
            return Outcome::Failed;
        }
        if (!dialog.Update(i + 1))
            return Outcome::Cancelled;
    }

    *complete = true;
    sink->finish(plan.end_ms(), ExportedReason);
    bool cancelled = false;
    while (!sink->wait_finalized(std::chrono::milliseconds(50)))
        cancelled = !dialog.Update(total) || cancelled;
    if (!files->is_finished(path)) {
        error = sink->result().error;
        return Outcome::Failed;
    }
    if (cancelled) {
        files->forget(path);
        boost::system::error_code ec;
        fs::remove(path, ec);
        return Outcome::Cancelled;
    }
    return Outcome::Saved;
}

} // namespace

void export_path_preview(GLCanvas3D& canvas, PathPreviewPlayer& player, const PathPreviewExportPlan& plan, PathPreviewExportFormat format)
{
    // Recordings are the automation runtime's, which starts without its server. None while OrcaSlicer closes.
    Mcp::AutomationRuntime* runtime = wxGetApp().automation();
    if (runtime == nullptr || NativeCommands::recording_active())
        return;

    Mcp::RecordingSettings settings = Mcp::load_recording_settings(*wxGetApp().app_config);
    const fs::path path = Mcp::timestamped_path(capture_folder(settings), "path-preview", ".mkv", {".mp4", ".gif"});
    const std::shared_ptr<Mcp::RecordingFiles> files = runtime->recorder().files();
    const uint64_t                             owner = files->new_owner();
    std::string error = files->reserve(owner, {{path, Mcp::RecordingFiles::Use::Recording}});

    const Outcome outcome = error.empty() ? write_frames(canvas, player, plan, path, files, owner, error) : Outcome::Failed;
    switch (outcome) {
    case Outcome::Cancelled: return;
    case Outcome::Interrupted:
        NativeCommands::notify_error(_L("The export stopped because the toolpaths changed."));
        return;
    case Outcome::Failed:
        // TRN %1% is why, in English.
        NativeCommands::notify_error(format_wxstr(_L("The toolpath playback could not be exported: %1%"), error));
        return;
    case Outcome::Saved: break;
    }

    const bool  gif = format == PathPreviewExportFormat::Gif;
    std::string no_ffmpeg;
    // The menu offers a GIF only with an ffmpeg. Should it be gone by now, the encode says so.
    if (!gif && !Mcp::find_ffmpeg(no_ffmpeg)) {
        NativeCommands::notify_saved(_L("Saved as MKV. Install ffmpeg to export an MP4 instead."), path);
        return;
    }
    Mcp::apply_encode_preset(settings, *Mcp::find_encode_preset("compatible"));
    settings.keep_raw_video_file = false;
    nlohmann::json encode = Mcp::encode_arguments(settings, Mcp::path_to_utf8(path));
    if (gif)
        encode = {{"path", encode["path"]}, {"codec", "gif"}, {"keep_raw_video_file", false}};
    if (!NativeCommands::encode_when_closed(std::move(encode)))
        NativeCommands::notify_saved(_L("Recording saved"), path);
}

} // namespace GUI
} // namespace Slic3r

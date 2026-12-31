#pragma once

namespace Slic3r {
namespace GUI {

class GLCanvas3D;
class PathPreviewExportPlan;
class PathPreviewPlayer;

// Plays the toolpaths frame by frame as `plan` says and saves them to a video in the recordings' folder, showing a
// progress dialog. The frames go into an .mkv, which recording_encode turns into an MP4 in the background.
// Without an ffmpeg to do that the .mkv is left. However it ends, the Preview is put back as it was.
// UI thread, outside any canvas frame.
void export_path_preview(GLCanvas3D& canvas, PathPreviewPlayer& player, const PathPreviewExportPlan& plan);

} // namespace GUI
} // namespace Slic3r

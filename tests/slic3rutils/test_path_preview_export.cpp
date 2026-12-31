#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "slic3r/GUI/PathPreviewExportPlan.hpp"
#include "slic3r/GUI/PathPreviewPlayback.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

using namespace Slic3r::GUI;
using Catch::Matchers::WithinAbs;
using Mode = PathPreviewPlayback::Mode;

namespace {

PathPreviewExportPlan::Input input(int layers, Mode mode, int fps)
{
    PathPreviewExportPlan::Input in;
    in.last_layer = layers - 1;
    in.mode       = mode;
    in.fps        = fps;
    return in;
}

// What each frame of the export shows, stepped as PathPreviewPlayer steps it.
std::vector<PathPreviewPosition> positions(const PathPreviewExportPlan& plan, Mode mode)
{
    PathPreviewPlayback playback;
    playback.set_mode(mode);
    playback.set_speed(plan.playback_speed());
    PathPreviewPosition pos = playback.play({plan.first_layer(), 0.0}, plan.first_layer(), plan.last_layer());

    std::vector<PathPreviewPosition> out;
    for (int i = 0; i < plan.frames(); ++i) {
        pos = playback.advance(pos, plan.last_layer(), plan.step_seconds());
        out.push_back(pos);
    }
    return out;
}

bool whole_print(const PathPreviewPosition& pos, const PathPreviewExportPlan& plan)
{
    return pos.layer == plan.last_layer() && pos.progress >= 1.0;
}

} // namespace

TEST_CASE("A fixed length gives its frames and ends on the whole print", "[PathPreviewExport]")
{
    const int  layers = GENERATE(1, 2, 60, 1500);
    const int  fps    = GENERATE(10, 30);
    const Mode mode   = GENERATE(Mode::Moves, Mode::Layers);
    auto       in     = input(layers, mode, fps);
    in.seconds        = 15;
    const PathPreviewExportPlan plan(in);

    REQUIRE(plan.frames() == 15 * fps);
    const std::vector<PathPreviewPosition> shown = positions(plan, mode);
    CHECK(whole_print(shown.back(), plan));
    if (mode == Mode::Moves)
        CHECK_FALSE(whole_print(shown[shown.size() - 3], plan));
}

TEST_CASE("At playback speed the export ends on the whole print, at most a frame early", "[PathPreviewExport]")
{
    const int    layers = GENERATE(2, 60, 299);
    const double speed  = GENERATE(0.25, 1.0, 16.0);
    const Mode   mode   = GENERATE(Mode::Moves, Mode::Layers);
    auto         in     = input(layers, mode, 30);
    in.speed            = speed;
    const PathPreviewExportPlan plan(in);

    CHECK_THAT(plan.playback_speed(), WithinAbs(speed, 1e-12));
    CHECK_THAT(plan.camera_speed(), WithinAbs(speed, 1e-12));
    const double per_layer = mode == Mode::Moves ? PathPreviewPlayback::MovesSecondsPerLayer : PathPreviewPlayback::LayersSecondsPerLayer;
    CHECK_THAT(plan.seconds(), WithinAbs(layers * per_layer / speed, 1e-9));
    CHECK_THAT(double(plan.frames()) / plan.fps(), WithinAbs(plan.seconds(), 1.0 / plan.fps() + 1e-9));

    const std::vector<PathPreviewPosition> shown = positions(plan, mode);
    REQUIRE(shown.size() >= 3);
    CHECK(whole_print(shown.back(), plan));
    if (mode == Mode::Moves)
        CHECK_FALSE(whole_print(shown[shown.size() - 3], plan));
}

TEST_CASE("Layer by layer, the last layer is shown as long as the others", "[PathPreviewExport]")
{
    auto in    = input(30, Mode::Layers, 30);
    in.seconds = 15;
    const PathPreviewExportPlan            plan(in);
    const std::vector<PathPreviewPosition> shown = positions(plan, Mode::Layers);
    const auto frames_of = [&](int layer) {
        return int(std::count_if(shown.begin(), shown.end(), [&](const PathPreviewPosition& p) { return p.layer == layer; }));
    };
    // 450 frames over 30 layers.
    for (int layer = 0; layer < 30; ++layer)
        CHECK_THAT(double(frames_of(layer)), WithinAbs(15.0, 1.0));
}

TEST_CASE("A fixed length moves the camera at its 1x rates", "[PathPreviewExport]")
{
    auto in    = input(1500, Mode::Moves, 30);
    in.speed   = 16.0;
    in.seconds = 15;
    CHECK_THAT(PathPreviewExportPlan(in).camera_speed(), WithinAbs(1.0, 1e-12));
}

TEST_CASE("A raised lower thumb shortens only the export at playback speed", "[PathPreviewExport]")
{
    auto in        = input(100, Mode::Moves, 30);
    in.first_layer = 90;
    CHECK_THAT(PathPreviewExportPlan(in).seconds(), WithinAbs(20.0, 1e-9));
    in.seconds = 15;
    const PathPreviewExportPlan plan(in);
    CHECK(plan.frames() == 450);
    CHECK(positions(plan, Mode::Moves).front().layer == 90);
}

TEST_CASE("At playback speed an export longer than ten minutes is refused", "[PathPreviewExport]")
{
    CHECK_FALSE(PathPreviewExportPlan(input(300, Mode::Moves, 30)).too_long());
    CHECK(PathPreviewExportPlan(input(301, Mode::Moves, 30)).too_long());
    auto in    = input(1500, Mode::Moves, 30);
    in.seconds = 60;
    CHECK_FALSE(PathPreviewExportPlan(in).too_long());
}

TEST_CASE("Frame times are even and the last frame is held for a second", "[PathPreviewExport]")
{
    auto in    = input(60, Mode::Moves, 30);
    in.seconds = 15;
    const PathPreviewExportPlan plan(in);
    CHECK(plan.frame_ms(0) == 0);
    CHECK(plan.frame_ms(1) == 33);
    CHECK(plan.frame_ms(3) == 100);
    CHECK(plan.frame_ms(300) == 10000);
    CHECK(plan.hold_frames() == 30);
    CHECK(plan.end_ms() == 16000);
}

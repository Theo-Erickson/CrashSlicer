#pragma once
// ORCA: Enums for the gizmo plane handles, kept free of heavy dependencies.

namespace Slic3r {
namespace GUI {

enum class PlaneHandlePosition { AtArrowEnd, AtIntersection, Midpoint };
enum class PlaneHandleShape    { Square, Circle };

} // namespace GUI
} // namespace Slic3r
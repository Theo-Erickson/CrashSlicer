#pragma once

#include <string>

namespace Slic3r::GUI {

// Preferences > "Show the other units on hover": a length, volume or weight shown in one unit system is shown in
// the other in a tooltip while the pointer is over it, in the 3D view's panels, the object info box and the
// Preview's legend. Holding Alt previews the other units for the whole panel; this answers for one value.

enum class Quantity { Length, Volume, Weight };

// Whether the preference is on.
bool other_units_on_hover();

// value, in millimetres, cubic millimetres or grams, written in the system other than the one shown: inches,
// cubic inches and ounces when the shown units are metric, and the metric units when they are imperial.
std::string other_units_text(double metric_value, Quantity quantity, bool imperial_shown);

// Whether the last ImGui item is hovered with the preference on. A caller showing several values checks it
// before writing them.
bool other_units_hovered();
// Shows text as the tooltip of the hovered item.
void show_other_units_tooltip(const std::string& text);
// While other_units_hovered(), shows other_units_text() as the tooltip of the last ImGui item.
void other_units_tooltip(double metric_value, Quantity quantity, bool imperial_shown);
// The tooltip of a value that already has one: tooltip, and with the preference on, the other units on a line below.
std::string with_other_units(const std::string& tooltip, double metric_value, Quantity quantity, bool imperial_shown);

} // namespace Slic3r::GUI

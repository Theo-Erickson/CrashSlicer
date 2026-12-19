#include "OtherUnits.hpp"

#include <cmath>

#include <boost/format.hpp>
#include <imgui/imgui.h>

#include "libslic3r/AppConfig.hpp"
#include "GUI_App.hpp"
#include "ImGuiWrapper.hpp"
#include "Gizmos/GizmoObjectManipulation.hpp"

namespace Slic3r::GUI {

bool other_units_on_hover()
{
    return wxGetApp().app_config->get_bool("show_other_units_on_hover");
}

std::string other_units_text(double metric_value, Quantity quantity, bool imperial_shown)
{
    const double in = GizmoObjectManipulation::in_to_mm;
    const auto   text = [](const char* format, double value) { return (boost::format(format) % value).str(); };
    switch (quantity) {
    case Quantity::Length:
        if (imperial_shown) // Metres past a metre, as the Preview writes the filament used.
            return std::fabs(metric_value) < 1000. ? text("%.2f mm", metric_value) : text("%.2f m", metric_value / 1000.);
        // A thousandth of an inch is finer than a printer places; past 100 in, a hundredth.
        return text(std::fabs(metric_value) < 100. * in ? "%.3f in" : "%.2f in", metric_value / in);
    case Quantity::Volume:
        return imperial_shown ? text(u8"%.2f mm³", metric_value) : text(u8"%.3f in³", metric_value / (in * in * in));
    case Quantity::Weight:
        return imperial_shown ? text("%.2f g", metric_value) : text("%.2f oz", metric_value / GizmoObjectManipulation::oz_to_g);
    }
    return {};
}

bool other_units_hovered()
{
    // Hovered first: the preference is read only for the item under the pointer.
    return ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && other_units_on_hover();
}

void show_other_units_tooltip(const std::string& text)
{
    wxGetApp().imgui()->tooltip(text, ImGui::GetFontSize() * 20.f);
}

void other_units_tooltip(double metric_value, Quantity quantity, bool imperial_shown)
{
    if (other_units_hovered())
        show_other_units_tooltip(other_units_text(metric_value, quantity, imperial_shown));
}

std::string with_other_units(const std::string& tooltip, double metric_value, Quantity quantity, bool imperial_shown)
{
    return other_units_on_hover() ? tooltip + "\n" + other_units_text(metric_value, quantity, imperial_shown) : tooltip;
}

} // namespace Slic3r::GUI

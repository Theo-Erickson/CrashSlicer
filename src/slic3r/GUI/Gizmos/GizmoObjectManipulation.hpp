#ifndef slic3r_GizmoObjectManipulation_hpp_
#define slic3r_GizmoObjectManipulation_hpp_

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>

#include "libslic3r/Point.hpp"
#include "libslic3r/Geometry.hpp"
#include <float.h>
#include <string>
#include <vector>
#include <utility>
#include <wx/string.h>

#include "slic3r/GUI/GUI_Geometry.hpp"
#include "GLGizmoAlignment.hpp"

//#include "slic3r/GUI/GLCanvas3D.hpp"

namespace Slic3r {
namespace GUI {

class ImGuiWrapper;
class Selection;
class GLCanvas3D;

class GizmoObjectManipulation
{
public:
    static const double in_to_mm;
    static const double mm_to_in;
    static const double g_to_oz;
    static const double oz_to_g;

    struct Cache
    {
        Vec3d position;
        Vec3d position_rounded;
        Vec3d rotation;
        Vec3d rotation_rounded;
        Vec3d absolute_rotation;
        Vec3d absolute_rotation_rounded;
        Vec3d scale;
        Vec3d scale_rounded;
        Vec3d size;
        Vec3d size_rounded;

        wxString move_label_string;
        wxString rotate_label_string;
        wxString scale_label_string;

        Cache() { reset(); }
        void reset()
        {
            position = position_rounded = Vec3d(DBL_MAX, DBL_MAX, DBL_MAX);
            rotation = rotation_rounded = Vec3d(DBL_MAX, DBL_MAX, DBL_MAX);
            scale = scale_rounded = Vec3d(DBL_MAX, DBL_MAX, DBL_MAX);
            size = size_rounded = Vec3d(DBL_MAX, DBL_MAX, DBL_MAX);
            move_label_string = wxString();
            rotate_label_string = wxString();
            scale_label_string = wxString();
        }
        bool is_valid() const { return position != Vec3d(DBL_MAX, DBL_MAX, DBL_MAX); }
    };

    Cache m_cache;

    bool            m_imperial_units { false };
    // Set when the units change, so that an input of the Move or Scale panel being edited is given the
    // value in the new units the next time the panel draws.
    bool            m_refresh_position_fields { false };
    bool            m_refresh_size_fields { false };
    // When Alt was pressed for the units preview; empty when no preview runs.
    std::optional<std::chrono::steady_clock::time_point> m_units_preview_start;
    bool            m_use_object_cs{false};
    // Mirroring buttons and their current state
    //enum MirrorButtonState {
    //    mbHidden,
    //    mbShown,
    //    mbActive
    //};
    //std::array<std::pair<ScalableButton*, MirrorButtonState>, 3> m_mirror_buttons;

    // Needs to be updated from OnIdle?
    bool            m_dirty = false;
    // Cached labels for the delayed update, not localized!
    std::string     m_new_title_string;
    std::string     m_new_move_label_string;
	std::string     m_new_rotate_label_string;
	std::string     m_new_scale_label_string;
    std::string     m_new_unit_string;
    Vec3d           m_new_position;
    Vec3d           m_new_rotation;
    Vec3d           m_new_absolute_rotation;
    Vec3d           m_new_scale;
    Vec3d           m_new_size;
    Vec3d           m_unscale_size;
    Vec3d           m_buffered_position;
    Vec3d           m_buffered_rotation;
    Vec3d           m_buffered_absolute_rotation;
    Vec3d           m_buffered_scale;
    Vec3d           m_buffered_size;
    Vec3d           cs_center;
    bool            m_new_enabled {true};
    bool            m_uniform_scale {true};
    // Does the object manipulation panel work in World or Local coordinates?
    ECoordinatesType m_coordinates_type{ECoordinatesType::World};

    bool            m_show_reset_0_rotation{false};
    bool            m_show_clear_rotation { false };
    bool            m_show_clear_scale { false };
    bool            m_enable_drop_to_bed { false };
    bool            m_enable_center_to_bed { false };
    enum class RotateType { None, Relative, Absolute
    };
    RotateType m_last_rotate_type{RotateType::None}; // 0:no input 1:relative 2:absolute

protected:
    float last_move_input_window_width = 0.0f;
    float last_rotate_input_window_width = 0.0f;
    float last_scale_input_window_width = 0.0f;

public:
    GizmoObjectManipulation(GLCanvas3D& glcanvas);
    ~GizmoObjectManipulation() {}

    bool        IsShown();
    void        UpdateAndShow(const bool show);
    // Converts the panels to the units of Preferences > Units, or to the other units while the preview shows.
    void update_ui_from_settings();

    // Holding Alt in the 3D view previews the other unit system in the Move and Scale panels, without changing
    // Preferences > Units. The preview shows once Alt has been held for units_preview_delay_ms, so the Alt of a
    // part selection click or a section plane wheel turn, which ends the preview, does not flash the other units.
    static constexpr int units_preview_delay_ms = 300;
    // False when the preview had already started, as on the auto-repeat of a held Alt.
    bool        start_units_preview();
    // True when the preview had started, so that the panels draw again in the saved units.
    bool        stop_units_preview();
    // Milliseconds until a started preview shows: 0 once it shows, or when none runs.
    int         units_preview_wait_ms() const;
    bool        is_units_preview_shown() const { return m_units_preview_start && units_preview_wait_ms() == 0; }
    // The units the Move and Scale panels and the object info box show: Preferences > Units, or the other
    // system while the preview shows.
    bool        imperial_units_shown() const;

    void        set_dirty() { m_dirty = true; }
	// Called from the App to update the UI if dirty.
	void		update_if_dirty();

    void        set_uniform_scaling(const bool uniform_scale);
    bool        get_uniform_scaling() const { return m_uniform_scale; }
    void        set_use_object_cs(bool flag){ if (m_use_object_cs != flag) m_use_object_cs = flag; }
    bool        get_use_object_cs() { return m_use_object_cs; }
    // Does the object manipulation panel work in World or Local coordinates?
    void        set_coordinates_type(ECoordinatesType type);
    ECoordinatesType get_coordinates_type() const { return m_coordinates_type; }
    bool        is_world_coordinates() const { return m_coordinates_type == ECoordinatesType::World; }
    bool        is_instance_coordinates() const { return m_coordinates_type == ECoordinatesType::Instance; }
    bool        is_local_coordinates() const { return m_coordinates_type == ECoordinatesType::Local; }

    const Cache& get_cache() {return m_cache; }
    void reset_cache() { m_cache.reset(); }

    void limit_scaling_ratio(Vec3d &scaling_factor) const;
    void on_change(const std::string& opt_key, int axis, double new_value);
    // `name` names the combo for automation when `label` is empty.
    bool render_combo(ImGuiWrapper *imgui_wrapper, const std::string &label, const std::vector<std::string> &lines, size_t &selection_idx, float label_width, float item_width,
                      const std::string &name = {});
    void do_render_move_window(ImGuiWrapper *imgui_wrapper, std::string window_name, float x, float y, float bottom_limit);
    void do_render_rotate_window(ImGuiWrapper *imgui_wrapper, std::string window_name, float x, float y, float bottom_limit);
    void do_render_scale_input_window(ImGuiWrapper* imgui_wrapper, std::string window_name, float x, float y, float bottom_limit);
    float max_unit_size(int number, Vec3d &vec1, Vec3d &vec2,std::string str);
    bool reset_button(ImGuiWrapper *imgui_wrapper, bool enabled);
    bool reset_zero_button(ImGuiWrapper *imgui_wrapper, bool enabled);
    bool bbl_checkbox(const wxString &label, bool &value);

    void set_init_rotation(const Geometry::Transformation &value);

    // Align/distribute state of the Move panel, which the Move gizmo previews.
    const GLGizmoAlignment     &get_alignment_helper() const { return m_alignment_helper; }
    GLGizmoAlignment::AlignType get_hovered_align_type() const { return m_hovered_align_type; }
    bool                        get_align_to_parent() const { return m_align_to_parent; }
    // When the Move gizmo opens or closes: no preview, and "Align selected" whenever the selection allows it.
    void                        reset_align_state();

private:
    // The unit after the position or size inputs, in the accent colour while the units preview shows. Its tooltip
    // tells how to preview and how to switch the units.
    void render_unit_label(ImGuiWrapper* imgui_wrapper);
    // A position or size field, of shown_value in the units shown, shows the other units on hover (OtherUnits.hpp).
    void other_units_tooltip_of_length(double shown_value) const;
    // A panel's shortcuts with the units ones added. Built when drawn, as Toggle Units can be rebound.
    std::vector<std::pair<wxString, wxString>> with_units_shortcuts(const std::vector<std::pair<wxString, wxString>>& shortcuts) const;

    void reset_settings_value();
    void update_settings_value(const Selection& selection);
    void update_buffered_value();

    // Show or hide scale/rotation reset buttons if needed
    void update_reset_buttons_visibility();
    //Show or hide mirror buttons
    //void update_mirror_buttons_visibility();

    // change values
    void change_position_value(int axis, double value);
    void change_rotation_value(int axis, double value);
    void change_absolute_rotation_value(int axis, double value);
    void change_scale_value(int axis, double value);
    void change_size_value(int axis, double value);
    void do_scale(int axis, const Vec3d &scale) const;
    void reset_position_value();
    void reset_rotation_value(bool reset_relative);
    void reset_scale_value();

    GLCanvas3D& m_glcanvas;
    unsigned int m_last_active_item { 0 };

    GLGizmoAlignment            m_alignment_helper;
    // Operation of the enabled align icon under the mouse.
    GLGizmoAlignment::AlignType m_hovered_align_type{GLGizmoAlignment::AlignType::NONE};
    // Align to the object or plate holding the selection rather than within the selection.
    bool                        m_align_to_parent{false};
    // Whether the selection can align within itself, tracked to detect when the selection crosses that threshold.
    bool                        m_can_align_within{false};

    // Contains all shortcuts in the format of {shortcut, description}, e.g. {alt + _L("Left mouse button"), _L("Part_selection")}
    std::vector<std::pair<wxString, wxString>> m_shortcuts_move;
    // Contains all shortcuts in the format of {shortcut, description}, e.g. {alt + _L("Left mouse button"), _L("Part_selection")}
    std::vector<std::pair<wxString, wxString>> m_shortcuts_rotate;
    // Contains all shortcuts in the format of {shortcut, description}, e.g. {alt + _L("Left mouse button"), _L("Part_selection")}
    std::vector<std::pair<wxString, wxString>> m_shortcuts_scale;

    Vec3d                           m_init_rotation;
    Transform3d                     m_init_rotation_scale_tran;
};

}}

#endif // slic3r_GizmoObjectManipulation_hpp_
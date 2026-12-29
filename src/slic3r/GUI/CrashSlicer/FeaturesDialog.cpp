#include "FeaturesDialog.hpp"

#include "FeatureManifest.hpp"
#include "FeatureRegistry.hpp"
#include "libslic3r_version.h"

#include "slic3r/GUI/GUI.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/Widgets/WebViewHostDialog.hpp"
#include "slic3r/plugin/PluginManager.hpp"

#include <libslic3r/Utils.hpp>

#include <boost/filesystem/path.hpp>
#include <nlohmann/json.hpp>

#include <atomic>
#include <map>
#include <string>
#include <utility>

#include <wx/app.h>
#include <wx/event.h>
#include <wx/gdicmn.h>
#include <wx/timer.h>
#include <wx/window.h>

namespace Slic3r { namespace GUI { namespace cs {

namespace {

constexpr int kRefreshIntervalMs = 1000;

FeaturesDialog* s_open = nullptr; // the one open hub

// Whether each feature that needs a restart is on in this run of the app, whatever its switch says by now.
std::map<std::string, bool> s_running_with;

const char* status_text(SeenStatus s)
{
    switch (s) {
    case SeenStatus::New: return "new";
    case SeenStatus::Updated: return "updated";
    case SeenStatus::Unchanged: return "";
    }
    return "";
}

// The page shows its placeholder for "" and for a file that is missing.
std::string gif_url(const FeatureEntry& f)
{
    if (f.gif.empty())
        return {};
    return into_u8(file_url_from_path(boost::filesystem::path(resources_dir()) / "crashslicer" / "features" / f.gif));
}

} // namespace

FeaturesDialog::FeaturesDialog(wxWindow* parent)
    : WebViewHostDialog(parent, wxID_ANY, _L("CrashSlicer features"))
    , m_seen_at_open(seen_record())
{
    create_webview("web/dialog/CrashSlicerFeatures/index.html", _L("CrashSlicer features"), wxSize(900, 680),
                   wxSize(720, 480));

    // A modeless dialog only hides on close by default; this one is made anew each time, in the language and with the
    // badges of that moment. A command already queued still runs: windows are deleted at idle, after queued events.
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
        mark_all_seen(); // also when the page never loaded, or the hub would open by itself at every start
        if (s_open == this)
            s_open = nullptr;
        Destroy();
    });

    m_refresh_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { refresh_states(); });
    m_refresh_timer.Start(kRefreshIntervalMs);
}

// Also reached without a close event, when the main window goes: on exit, and when a language change rebuilds it.
FeaturesDialog::~FeaturesDialog()
{
    m_alive->store(false, std::memory_order_release);
    if (s_open == this)
        s_open = nullptr;
}

nlohmann::json FeaturesDialog::localized_strings() const
{
    return {
        {"list_label", _u8L("Features")}, // read by screen readers
        {"cat_modeling", _u8L("Modeling")},
        {"cat_interface", _u8L("Interface")},
        {"cat_preview", _u8L("Preview")},
        {"cat_plugins", _u8L("Plugins")},
        // TRN A group of features: the app's own icons, colors and name.
        {"cat_branding", _u8L_CONTEXT("Look", "Feature category")},
        {"on", _u8L("On")},
        {"off", _u8L("Off")},
        // TRN How many features of a group are switched on. %s is a fraction such as 6/8.
        {"count_on", _u8L("%s on")},
        // TRN A link to a feature's source code. %s is the name of a git branch.
        {"branch", _u8L("%s on GitHub")},
        // TRN A badge on a feature the user has not seen before.
        {"new", _u8L_CONTEXT("New", "Feature badge")},
        // TRN A badge on a feature that changed since the user last saw it.
        {"updated", _u8L_CONTEXT("Updated", "Feature badge")},
        // TRN %s is a version number such as 1.3.
        {"version", _u8L("Version %s")},
        // TRN %s is a date such as 2026-12-01.
        {"updated_on", _u8L("Updated %s")},
        {"updated_unknown", _u8L("Updated: unknown")},
        {"open_settings", _u8L("Open settings")},
        {"restart", _u8L("Takes effect after restart")},
        {"always_on", _u8L("Always on")},
        {"switch_failed", _u8L("This feature could not be switched. The log has the reason.")},
        {"no_gif", _u8L("No preview yet")},
        {"show_on_update", _u8L("Show this window when CrashSlicer adds a feature")},
        {"empty", _u8L("No features found")},
    };
}

void FeaturesDialog::on_script_message(const nlohmann::json& payload)
{
    if (handle_common_script_command(payload))
        return;
    // Out of the web view's callback, as PluginsConfigDialog does: GTK and macOS deliver it on the native stack, where
    // opening a dialog (Preferences, Plugins) is unsafe.
    wxGetApp().CallAfter([this, alive = m_alive, payload]() {
        // The switches and the settings dialogs use the main window, which is going away or half built in these states.
        if (alive->load(std::memory_order_acquire) && !wxGetApp().is_closing() && !wxGetApp().is_recreating_gui())
            handle_web_command(payload);
    });
}

void FeaturesDialog::handle_web_command(const nlohmann::json& payload)
{
    const std::string command = payload.value("command", "");
    if (command == "request_init") {
        send_init();
        return;
    }
    if (command == "set_show_on_update") {
        set_show_on_update(payload.value("on", true));
        return;
    }

    const FeatureEntry* f = find_feature(payload.value("id", ""));
    if (f == nullptr)
        return;
    if (command == "set_enabled") {
        const bool on = payload.value("on", true);
        const bool ok = set_enabled(*f, on);
        if (f->switch_kind == SwitchKind::Plugin)
            m_loading_plugin = ok && on ? f : nullptr;
        send_state(*f); // before "switch_failed": the page clears its error on a state
        if (!ok)
            send_switch_failed(*f);
    } else if (command == "open_settings") {
        open_feature_settings(*f);
    } else if (command == "open_branch") {
        if (const std::string url = branch_url(*f); !url.empty())
            wxGetApp().open_browser_with_warning_dialog(from_u8(url));
    }
}

void FeaturesDialog::open_feature_settings(const FeatureEntry& f)
{
    const auto alive = m_alive; // a language change in Preferences rebuilds the main window, and this dialog goes with it
    open_settings(f);
    if (!alive->load(std::memory_order_acquire) || wxTheApp->IsScheduledForDestruction(this) ||
        wxTheApp->IsScheduledForDestruction(GetParent()))
        return;
    refresh_states();
    // Preferences and the shortcuts dialog are modal and have closed by now, which activates the main window. The
    // Plugins dialog is not modal: it has just opened and stays in front.
    if (f.settings_kind != SettingsKind::Plugins)
        restore_z_order();
}

FeaturesDialog::SwitchState FeaturesDialog::switch_state(const FeatureEntry& f)
{
    const bool enabled = is_enabled(f);
    const auto it      = s_running_with.find(f.id); // only features that need a restart are in it
    return {enabled, it != s_running_with.end() && it->second != enabled};
}

void FeaturesDialog::send_init()
{
    nlohmann::json list = nlohmann::json::array();
    for (const FeatureEntry& f : features()) {
        const FeatureText* text = feature_text(f.id);
        if (text == nullptr)
            continue;
        const SwitchState state = switch_state(f);
        m_sent[f.id]            = state;
        list.push_back({
            {"id", f.id},
            {"category", f.category},
            {"name", into_u8(text->name)},
            {"description", into_u8(text->description)},
            {"hint", into_u8(text->settings_hint)},
            {"version", f.version},
            {"updated", updated_date(f.id)},
            {"gif", gif_url(f)},
            {"branch", f.branch},
            {"has_switch", has_switch(f)},
            {"enabled", state.first},
            {"restart_pending", state.second},
            {"has_settings", f.settings_kind == SettingsKind::Preference || f.settings_kind == SettingsKind::Shortcuts ||
                                 f.settings_kind == SettingsKind::Plugins},
            {"status", status_text(seen_status(f, m_seen_at_open))},
        });
    }
    call_web_handler({{"command", "init"},
                      {"features", std::move(list)},
                      {"show_on_update", show_on_update()},
                      {"app_version", std::string("CrashSlicer ") + SoftFever_VERSION}});
    // Here rather than on close, which the main window closing with the hub open would skip: the hub would then open
    // by itself again at the next start.
    mark_all_seen();
}

void FeaturesDialog::send_state(const FeatureEntry& f)
{
    const SwitchState state = switch_state(f);
    m_sent[f.id]            = state;
    call_web_handler({{"command", "state"}, {"id", f.id}, {"enabled", state.first}, {"restart_pending", state.second}});
}

void FeaturesDialog::send_switch_failed(const FeatureEntry& f)
{
    call_web_handler({{"command", "switch_failed"}, {"id", f.id}});
}

void FeaturesDialog::refresh_states()
{
    // Only what changed: on a state the page rebuilds its rows and clears its error.
    for (const FeatureEntry& f : features())
        if (const auto sent = m_sent.find(f.id); sent != m_sent.end() && sent->second != switch_state(f))
            send_state(f);

    if (m_loading_plugin == nullptr)
        return;
    if (!is_enabled(*m_loading_plugin)) {
        send_switch_failed(*m_loading_plugin);
        m_loading_plugin = nullptr;
    } else if (PluginManager::instance().is_plugin_loaded(m_loading_plugin->switch_key)) {
        m_loading_plugin = nullptr;
    }
}

void note_features_at_startup()
{
    for (const FeatureEntry& f : features())
        if (f.restart_needed)
            s_running_with.emplace(f.id, is_enabled(f));
}

void note_features_after_rebuild()
{
    // The settings tabs were made anew, with or without the Favorites button. The splash only shows at startup.
    if (const auto it = s_running_with.find("favorite_settings"); it != s_running_with.end())
        it->second = feature_on("favorite_settings");
}

void open_features_dialog(wxWindow* parent)
{
    // A hub of a main window that is being replaced goes with it.
    if (s_open != nullptr && !wxTheApp->IsScheduledForDestruction(s_open->GetParent())) {
        s_open->Raise();
        return;
    }
    s_open = new FeaturesDialog(parent);
    s_open->Show();
}

}}} // namespace Slic3r::GUI::cs

#pragma once

#include "FeatureManifest.hpp"

#include "slic3r/GUI/Widgets/WebViewHostDialog.hpp"

#include <nlohmann/json_fwd.hpp>

#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <utility>

#include <wx/timer.h>

class wxWindow;

namespace Slic3r { namespace GUI { namespace cs {

// CrashSlicer: the Features hub. Lists every CrashSlicer feature (FeatureRegistry) with its GIF, description, version,
// last-changed date and switch, and opens its settings. Non-modal. Showing the list marks every feature seen.
class FeaturesDialog : public WebViewHostDialog
{
public:
    explicit FeaturesDialog(wxWindow* parent);
    ~FeaturesDialog() override;

private:
    using SwitchState = std::pair<bool, bool>; // enabled, restart pending

    void           on_script_message(const nlohmann::json& payload) override;
    nlohmann::json localized_strings() const override;
    void           handle_web_command(const nlohmann::json& payload);
    void           send_init();
    void           send_state(const FeatureEntry& feature);
    void           send_switch_failed(const FeatureEntry& feature);
    void           open_feature_settings(const FeatureEntry& feature);
    // Sends the state of each feature whose switch is no longer as the page shows it.
    void           refresh_states();

    static SwitchState switch_state(const FeatureEntry& feature);

    // Taken when the dialog opens, so "New" and "Updated" stay on the rows until it closes.
    std::map<std::string, std::string> m_seen_at_open;
    // What the page shows, by feature id. Empty until the page has asked for the list.
    std::map<std::string, SwitchState> m_sent;
    // The plugin feature the hub turned on that is still loading: the load can fail.
    const FeatureEntry* m_loading_plugin = nullptr;
    // The switches also change outside the hub: in Preferences, in the Plugins dialog, on the 3D view's toolbar, and
    // when a plugin's load ends in the background. They share no notification, so the open hub looks again regularly.
    wxTimer m_refresh_timer;

    std::shared_ptr<std::atomic<bool>> m_alive = std::make_shared<std::atomic<bool>>(true);
};

// Opens the hub, or raises it when it's already open. `parent` is the main window.
void open_features_dialog(wxWindow* parent);

// Record which features that need a restart the app runs with, for the hub's "Takes effect after restart" note: call
// the first at startup, before the user can switch any, and the second after the main window was rebuilt.
void note_features_at_startup();
void note_features_after_rebuild();

}}} // namespace Slic3r::GUI::cs

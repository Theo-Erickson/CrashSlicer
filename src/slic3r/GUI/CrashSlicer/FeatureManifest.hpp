#pragma once

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

// CrashSlicer: the data side of the Features hub, read from resources/crashslicer/features.json. Pure: no wx and no
// app, so the tests can check it without one. FeatureRegistry joins it with the app.
namespace Slic3r { namespace GUI { namespace cs {

// Where a feature's on/off switch is stored.
enum class SwitchKind {
    Preference,       // a checkbox preference of the Preferences dialog: switch_key
    ChoicePreference, // a choice preference: off writes choice_off, on writes choice_on (the preference's fallback when empty)
    Section,          // an app config value "1"/"0": switch_section / switch_key
    Gate,             // the hub's own switch, for a feature that has none (FeatureRegistry::feature_on)
    Plugin,           // a plugin's enable state: switch_key is the plugin key
    None              // no switch: always on
};

// Where "Open settings" goes.
enum class SettingsKind {
    Preference, // the Preferences dialog, on settings_key's tab, with the row highlighted
    Shortcuts,  // the keyboard shortcuts dialog, on the 3D view's page
    Plugins,    // the Plugins dialog
    Hint,       // no button: the feature's hint text says where its controls are
    None        // nothing
};

struct FeatureEntry
{
    std::string  id;       // stable, [a-z0-9_]+
    std::string  category; // modeling, interface, preview, plugins or branding
    std::string  version;  // MAJOR.MINOR, bumped by hand when the feature's behavior changes
    std::string  gif;      // file name in resources/crashslicer/features, or ""
    std::string  branch;   // the git branch it was built on, or ""
    SwitchKind   switch_kind = SwitchKind::None;
    std::string  switch_key;
    std::string  switch_section;
    std::string  choice_off, choice_on;
    bool         section_default = false; // a Section switch's state while nothing is stored
    SettingsKind settings_kind = SettingsKind::None;
    std::string  settings_key;
    bool         restart_needed = false;
};

struct ManifestResult
{
    std::vector<FeatureEntry> features; // in the manifest's order
    std::vector<std::string>  errors;   // one per skipped entry, for the log
};

// Reads the manifest. An entry with a bad id, a duplicate id, an unknown category, a version that is not MAJOR.MINOR,
// a branch name with odd characters, an unknown switch or settings kind, or a switch missing its key is skipped and
// named in `errors`. A document that is not an array gives no features and one error.
ManifestResult parse_manifest(const nlohmann::json& doc);

bool valid_version(const std::string& version);

// The page of the feature's branch on CrashSlicer's GitHub, or "" for a feature without one.
std::string branch_url(const FeatureEntry& feature);

// Whether a Gate or Section switch whose stored value is `stored` is on; `when_absent` while nothing is stored.
bool stored_switch_on(const std::string& stored, bool when_absent);

// The values to try, in order, when a ChoicePreference switch is turned on: the one it has now, the one it had before the
// hub turned it off, the manifest's, then the preference's fallback. Without empty values, repeats and choice_off.
std::vector<std::string> choices_to_restore(const FeatureEntry& feature,
                                            const std::string&  current,
                                            const std::string&  remembered,
                                            const std::string&  fallback);

// The seen record, "id@version;id@version", as the app config stores it. Malformed parts are dropped.
std::map<std::string, std::string> parse_seen(const std::string& text);
std::string                        serialize_seen(const std::vector<FeatureEntry>& features);

enum class SeenStatus { New, Updated, Unchanged };
SeenStatus seen_status(const FeatureEntry& feature, const std::map<std::string, std::string>& seen);

// True on first launch (nothing seen yet), or when a feature is new and the user lets the hub open after updates.
// A feature that is only updated never opens it.
bool should_auto_open(const std::vector<FeatureEntry>&              features,
                      const std::map<std::string, std::string>&      seen,
                      bool                                           show_on_update);

}}} // namespace Slic3r::GUI::cs

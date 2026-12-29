#pragma once

#include "FeatureManifest.hpp"

#include <map>
#include <string>
#include <vector>

#include <wx/string.h>

// CrashSlicer: the app side of the Features hub. Joins the manifest (resources/crashslicer/features.json), the dates the
// build baked in from git, and the translated text, and reads and writes each feature's own switch. UI thread.
namespace Slic3r { namespace GUI { namespace cs {

struct FeatureText
{
    wxString name;
    wxString description;
    wxString settings_hint; // where the feature's controls are, for a feature whose settings are a hint
};

// The features of the manifest that have text, in its order. Read once; problems go to the log.
const std::vector<FeatureEntry>& features();
const FeatureEntry*              find_feature(const std::string& id);
// The text of `id` in the app's current language, or null for an id without text. The next call for the same id
// refreshes it, as the language can change while the app runs.
const FeatureText* feature_text(const std::string& id);
// The date of the newest commit touching the feature's files, YYYY-MM-DD, or "" where the build had no git.
std::string updated_date(const std::string& id);

bool has_switch(const FeatureEntry& feature);
bool is_enabled(const FeatureEntry& feature);
// Writes the feature's own switch, saves the app config and applies the change as Preferences does. False when the
// switch refused (a plugin that can't be turned on); the feature is then as it was. A plugin loads in the background
// after this returns, and counts as enabled meanwhile.
bool set_enabled(const FeatureEntry& feature, bool on);
// Opens the feature's settings: Preferences on the row, the shortcuts dialog or the Plugins dialog. Nothing for a hint.
void open_settings(const FeatureEntry& feature);

// The gate of a feature with no switch of its own: false only when the Features hub turned `id` off. Cheap, and safe
// to call before the app config is loaded or without an app.
bool feature_on(const char* id);

// The seen record and the "open after updates" switch, in the app config's crashslicer_features section.
std::map<std::string, std::string> seen_record();
void                               mark_all_seen();
bool                               show_on_update();
void                               set_show_on_update(bool on);

}}} // namespace Slic3r::GUI::cs

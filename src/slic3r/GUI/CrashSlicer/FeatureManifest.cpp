#include "FeatureManifest.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace Slic3r { namespace GUI { namespace cs {

namespace {

bool valid_id(const std::string& id)
{
    return !id.empty() && std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return std::islower(c) || std::isdigit(c) || c == '_';
    });
}

// The categories the hub's page has a heading for (features.js); it would not list a feature of any other.
bool valid_category(const std::string& category)
{
    return category == "modeling" || category == "interface" || category == "preview" || category == "plugins" ||
           category == "branding";
}

// Only what a branch of ours is named with, as the name goes into a web address.
bool valid_branch(const std::string& branch)
{
    return std::all_of(branch.begin(), branch.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.';
    });
}

std::string text_of(const nlohmann::json& obj, const char* key)
{
    const auto it = obj.find(key);
    return it != obj.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool read_switch(const nlohmann::json& sw, FeatureEntry& f, std::string& error)
{
    const std::string kind = sw.is_object() ? text_of(sw, "kind") : std::string();
    if (kind == "preference") {
        f.switch_kind = SwitchKind::Preference;
        f.switch_key  = text_of(sw, "key");
    } else if (kind == "choice_preference") {
        f.switch_kind = SwitchKind::ChoicePreference;
        f.switch_key  = text_of(sw, "key");
        f.choice_off  = text_of(sw, "off");
        f.choice_on   = text_of(sw, "on");
        if (f.choice_off.empty()) {
            error = "a choice_preference switch needs \"off\"";
            return false;
        }
    } else if (kind == "section") {
        f.switch_kind    = SwitchKind::Section;
        f.switch_section = text_of(sw, "section");
        f.switch_key     = text_of(sw, "key");
        if (const auto it = sw.find("default"); it != sw.end() && it->is_boolean())
            f.section_default = it->get<bool>();
        if (f.switch_section.empty()) {
            error = "a section switch needs \"section\"";
            return false;
        }
    } else if (kind == "plugin") {
        f.switch_kind = SwitchKind::Plugin;
        f.switch_key  = text_of(sw, "plugin");
    } else if (kind == "gate") {
        f.switch_kind = SwitchKind::Gate;
        return true;
    } else if (kind == "none") {
        f.switch_kind = SwitchKind::None;
        return true;
    } else {
        error = "unknown switch kind \"" + kind + "\"";
        return false;
    }
    if (f.switch_key.empty()) {
        error = "the switch has no key";
        return false;
    }
    return true;
}

bool read_settings(const nlohmann::json& st, FeatureEntry& f, std::string& error)
{
    const std::string kind = st.is_object() ? text_of(st, "kind") : std::string();
    if (kind == "preference") {
        f.settings_kind = SettingsKind::Preference;
        f.settings_key  = text_of(st, "key");
        if (f.settings_key.empty()) {
            error = "preference settings need \"key\"";
            return false;
        }
    } else if (kind == "shortcuts")
        f.settings_kind = SettingsKind::Shortcuts;
    else if (kind == "plugins")
        f.settings_kind = SettingsKind::Plugins;
    else if (kind == "hint")
        f.settings_kind = SettingsKind::Hint;
    else if (kind == "none")
        f.settings_kind = SettingsKind::None;
    else {
        error = "unknown settings kind \"" + kind + "\"";
        return false;
    }
    return true;
}

} // namespace

bool valid_version(const std::string& version)
{
    const size_t dot = version.find('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == version.size())
        return false;
    for (size_t i = 0; i < version.size(); ++i)
        if (i != dot && !std::isdigit(static_cast<unsigned char>(version[i])))
            return false;
    return true;
}

ManifestResult parse_manifest(const nlohmann::json& doc)
{
    ManifestResult result;
    if (!doc.is_array()) {
        result.errors.emplace_back("the manifest is not a JSON array");
        return result;
    }
    std::set<std::string> ids;
    for (size_t i = 0; i < doc.size(); ++i) {
        const nlohmann::json& e     = doc[i];
        const std::string     where = "entry " + std::to_string(i);
        if (!e.is_object()) {
            result.errors.push_back(where + ": not an object");
            continue;
        }
        FeatureEntry f;
        f.id       = text_of(e, "id");
        f.category = text_of(e, "category");
        f.version  = text_of(e, "version");
        f.gif      = text_of(e, "gif");
        f.branch   = text_of(e, "branch");
        if (const auto it = e.find("restart_needed"); it != e.end() && it->is_boolean())
            f.restart_needed = it->get<bool>();
        std::string error;
        if (!valid_id(f.id))
            error = "bad id \"" + f.id + "\"";
        else if (ids.count(f.id))
            error = "duplicate id \"" + f.id + "\"";
        else if (!valid_category(f.category))
            error = "unknown category \"" + f.category + "\"";
        else if (!valid_version(f.version))
            error = "bad version \"" + f.version + "\"";
        else if (!valid_branch(f.branch))
            error = "bad branch \"" + f.branch + "\"";
        else if (read_switch(e.value("switch", nlohmann::json()), f, error))
            read_settings(e.value("settings", nlohmann::json()), f, error); // sets `error` when it refuses
        if (!error.empty()) {
            result.errors.push_back(where + " (" + f.id + "): " + error);
            continue;
        }
        ids.insert(f.id);
        result.features.push_back(std::move(f));
    }
    return result;
}

std::string branch_url(const FeatureEntry& feature)
{
    return feature.branch.empty() ? std::string() : "https://github.com/Theo-Erickson/CrashSlicer/tree/" + feature.branch;
}

bool stored_switch_on(const std::string& stored, bool when_absent)
{
    return stored.empty() ? when_absent : stored != "0" && stored != "false";
}

std::vector<std::string> choices_to_restore(const FeatureEntry& feature,
                                            const std::string&  current,
                                            const std::string&  remembered,
                                            const std::string&  fallback)
{
    std::vector<std::string> out;
    for (const std::string& value : {current, remembered, feature.choice_on, fallback})
        if (!value.empty() && value != feature.choice_off && std::find(out.begin(), out.end(), value) == out.end())
            out.push_back(value);
    return out;
}

std::map<std::string, std::string> parse_seen(const std::string& text)
{
    std::map<std::string, std::string> seen;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end  = std::min(text.find(';', start), text.size());
        const std::string part = text.substr(start, end - start);
        const size_t at   = part.find('@');
        if (at != std::string::npos && at > 0 && valid_version(part.substr(at + 1)))
            seen[part.substr(0, at)] = part.substr(at + 1);
        start = end + 1;
    }
    return seen;
}

std::string serialize_seen(const std::vector<FeatureEntry>& features)
{
    std::string text;
    for (const FeatureEntry& f : features) {
        if (!text.empty())
            text += ';';
        text += f.id + '@' + f.version;
    }
    return text;
}

SeenStatus seen_status(const FeatureEntry& feature, const std::map<std::string, std::string>& seen)
{
    const auto it = seen.find(feature.id);
    if (it == seen.end())
        return SeenStatus::New;
    return it->second == feature.version ? SeenStatus::Unchanged : SeenStatus::Updated;
}

bool should_auto_open(const std::vector<FeatureEntry>& features, const std::map<std::string, std::string>& seen,
                      bool show_on_update)
{
    if (seen.empty())
        return !features.empty();
    if (!show_on_update)
        return false;
    return std::any_of(features.begin(), features.end(),
                       [&seen](const FeatureEntry& f) { return seen_status(f, seen) == SeenStatus::New; });
}

}}} // namespace Slic3r::GUI::cs

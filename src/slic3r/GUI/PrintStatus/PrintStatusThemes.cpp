#include "PrintStatusThemes.hpp"

#include "libslic3r/Utils.hpp"

#include <boost/algorithm/string/case_conv.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/log/trivial.hpp>
#include <boost/nowide/fstream.hpp>
#include <boost/system/error_code.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>

namespace fs = boost::filesystem;

namespace Slic3r { namespace GUI {

const std::string& default_print_status_theme()
{
    static const std::string id = "orca";
    return id;
}

fs::path bundled_print_status_themes_dir() { return fs::path(resources_dir()) / "images" / "print_status"; }

fs::path user_print_status_themes_dir() { return fs::path(data_dir()) / "print_status_themes"; }

namespace {

fs::path status_gif(const fs::path& dir, PrintStatus status)
{
    return dir / (std::string("status_") + print_status_id(status) + ".gif");
}

bool has_status_gif(const fs::path& dir)
{
    boost::system::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (boost::istarts_with(name, "status_") && boost::iends_with(name, ".gif"))
            return true;
    }
    return false;
}

// The theme in `dir`, its name and description from theme.json where it has one. A theme.json that does not parse is
// logged and ignored: the theme still shows, under its folder's name.
PrintStatusTheme load_theme(const fs::path& dir, bool bundled)
{
    PrintStatusTheme theme;
    theme.id      = dir.filename().string();
    theme.name    = theme.id;
    theme.dir     = dir;
    theme.bundled = bundled;

    const fs::path manifest = dir / "theme.json";
    boost::system::error_code ec;
    if (fs::is_regular_file(manifest, ec)) {
        boost::nowide::ifstream in(manifest.string());
        const nlohmann::json    j = nlohmann::json::parse(in, nullptr, /* allow_exceptions */ false);
        if (j.is_object()) {
            if (j.contains("name") && j["name"].is_string() && !j["name"].get<std::string>().empty())
                theme.name = j["name"].get<std::string>();
            if (j.contains("description") && j["description"].is_string())
                theme.description = j["description"].get<std::string>();
        } else {
            BOOST_LOG_TRIVIAL(warning) << "Print status theme: ignoring " << manifest.string() << ", it is not a JSON object";
        }
    }
    return theme;
}

// The themes directly under `root`, in no particular order.
std::vector<PrintStatusTheme> themes_in(const fs::path& root, bool bundled)
{
    std::vector<PrintStatusTheme> themes;
    boost::system::error_code     ec;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        boost::system::error_code dir_ec;
        if (fs::is_directory(it->path(), dir_ec) && has_status_gif(it->path()))
            themes.push_back(load_theme(it->path(), bundled));
    }
    return themes;
}

} // namespace

std::vector<PrintStatusTheme> list_print_status_themes(const fs::path& bundled_dir, const fs::path& user_dir)
{
    std::vector<PrintStatusTheme> themes = themes_in(bundled_dir, true);

    // A user theme replaces Orca's theme of the same id, else it is added. It may hold only the GIFs the user changed,
    // so it keeps Orca's folder for the rest.
    for (PrintStatusTheme& user : themes_in(user_dir, false)) {
        auto same = std::find_if(themes.begin(), themes.end(), [&user](const PrintStatusTheme& t) { return t.id == user.id; });
        if (same != themes.end()) {
            user.replaced_dir = same->dir;
            *same             = std::move(user);
        } else
            themes.push_back(std::move(user));
    }

    // The default first, then by name, case ignored. The id breaks ties so the order never depends on the folder's.
    const std::string& default_id = default_print_status_theme();
    std::sort(themes.begin(), themes.end(), [&default_id](const PrintStatusTheme& a, const PrintStatusTheme& b) {
        if ((a.id == default_id) != (b.id == default_id))
            return a.id == default_id;
        const std::string an = boost::to_lower_copy(a.name), bn = boost::to_lower_copy(b.name);
        return an != bn ? an < bn : a.id < b.id;
    });
    return themes;
}

fs::path print_status_icon_path(const std::vector<PrintStatusTheme>& themes, const std::string& theme_id, PrintStatus status)
{
    boost::system::error_code ec;
    // The chosen theme, then the default; for each, the user's folder before the Orca folder it replaces.
    for (const std::string& id : {theme_id, default_print_status_theme()}) {
        auto theme = std::find_if(themes.begin(), themes.end(), [&id](const PrintStatusTheme& t) { return t.id == id; });
        if (theme == themes.end())
            continue;
        for (const fs::path& dir : {theme->dir, theme->replaced_dir}) {
            if (dir.empty())
                continue;
            const fs::path gif = status_gif(dir, status);
            if (fs::is_regular_file(gif, ec))
                return gif;
        }
    }
    return {};
}

}} // namespace Slic3r::GUI

#pragma once

#include "PrintStatusState.hpp"

#include <boost/filesystem/path.hpp>

#include <string>
#include <vector>

// The icon themes of the print status icon.
//
// A theme is a folder holding one GIF per state, named "status_<id>.gif" after print_status_id(), and optionally a
// theme.json ({"name": ..., "author": ..., "description": ...}) whose name the theme lists are shown under. Orca's own
// themes are in resources/images/print_status; the user's go in <data_dir>/print_status_themes, where a folder with
// the id of one of Orca's replaces it, so a theme can be changed by copying it there. A theme may leave states out: those
// show the default theme's icon. Nothing is ever written to either folder here, so the resources may be read-only.
namespace Slic3r { namespace GUI {

struct PrintStatusTheme
{
    std::string             id;          // the folder's name, stored in the app config
    std::string             name;        // theme.json's name, else the id
    std::string             description; // theme.json's description, may be empty
    boost::filesystem::path dir;
    boost::filesystem::path replaced_dir;    // for a user theme that replaces one of Orca's: Orca's folder, whose GIFs
                                             // fill the states the user's leaves out
    bool                    bundled = false; // one of Orca's themes (not replaced by the user's)
};

// The theme shown where none was chosen, or the chosen one is gone.
const std::string& default_print_status_theme();

// The folders the app reads its themes from: Orca's, and the user's (which may not exist yet).
boost::filesystem::path bundled_print_status_themes_dir();
boost::filesystem::path user_print_status_themes_dir();

// The themes in `bundled_dir` and `user_dir`: the default theme first, then Orca's others and the user's, each by
// name. A folder without any status GIF is not a theme. Either folder may be missing.
std::vector<PrintStatusTheme> list_print_status_themes(const boost::filesystem::path& bundled_dir,
                                                       const boost::filesystem::path& user_dir);

// The GIF `theme_id` shows for `status`: the theme's own, else the default theme's. Empty when neither has one.
boost::filesystem::path print_status_icon_path(const std::vector<PrintStatusTheme>& themes,
                                               const std::string&                   theme_id,
                                               PrintStatus                          status);

}} // namespace Slic3r::GUI

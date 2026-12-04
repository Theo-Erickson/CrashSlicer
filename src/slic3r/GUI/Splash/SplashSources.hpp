#pragma once
// Where the animated splash screen's background comes from.
//
// The animated splash plays a GIF behind the logo, the version and the loading progress. Every GIF it can play is in
// one folder the user owns, "splash" in the data directory, so the user can add, delete, replace or edit any of them.
// Orca's own GIFs ship read-only in resources/splash and are copied into that folder once each (seed_splash_dir()).
//
// The choice is stored in the app configuration as "splash_theme", one of:
//   - "classic" or nothing: Orca's static splash screen (SplashScreen in GUI_App.cpp), the default.
//   - the name of a GIF in the splash folder without ".gif", e.g. "circuit" for <data dir>/splash/circuit.gif.
// A name whose GIF is missing shows the classic splash, so a deleted GIF never leaves startup without a splash.

#include <string>
#include <vector>

namespace Slic3r {

class AppConfig;

namespace GUI {

// The "splash_theme" value of Orca's static splash screen.
inline const char* splash_classic_key() { return "classic"; }

// The folder of the GIFs Orca ships: resources/splash. Read-only; seed_splash_dir() copies them to splash_dir().
std::string splash_bundled_dir();

// The splash folder the user owns: "splash" in the data directory, next to the user presets. It may not exist yet.
std::string splash_dir();

// Creates splash_dir() and copies into it each GIF of splash_bundled_dir() that was never copied before. The names
// copied are kept in `config` ("splash_seeded"), so a GIF the user deleted is not brought back, while a GIF added in
// a later release still arrives. A GIF the user already has under the same name is left as it is.
void seed_splash_dir(AppConfig& config);

// The names of the GIFs in splash_dir() (file names without ".gif"), sorted. Each name is its "splash_theme" value.
std::vector<std::string> splash_names();

// What a "splash_theme" value shows.
struct SplashSource
{
    std::string gif_path;        // the GIF's full path (UTF-8); empty for the classic splash
    bool        darken = false;  // not one of Orca's GIFs, so not made for the splash: dim it so the text reads
};
// The source `key` stands for: the classic splash unless `key` names a GIF in splash_dir(). Only a plain name is
// accepted, so a hand-edited value cannot point outside the folder.
SplashSource splash_source(const std::string& key);

} // namespace GUI
} // namespace Slic3r

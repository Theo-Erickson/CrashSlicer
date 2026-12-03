#include "SplashSources.hpp"

#include <algorithm>

#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/filesystem.hpp>
#include <boost/log/trivial.hpp>

#include "libslic3r/AppConfig.hpp"
#include "libslic3r/Utils.hpp"

namespace Slic3r {
namespace GUI {

namespace fs = boost::filesystem;

namespace {

// The .gif files in `dir`, sorted by file name.
std::vector<fs::path> gif_files(const fs::path& dir)
{
    std::vector<fs::path>     files;
    boost::system::error_code ec;
    if (!fs::is_directory(dir, ec))
        return files;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (fs::is_regular_file(it->status()) && boost::iequals(it->path().extension().string(), ".gif"))
            files.push_back(it->path());
    std::sort(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) { return a.filename() < b.filename(); });
    return files;
}

std::vector<std::string> names_of(const std::vector<fs::path>& files)
{
    std::vector<std::string> names;
    for (const fs::path& file : files)
        names.push_back(file.stem().string());
    return names;
}

bool contains(const std::vector<std::string>& names, const std::string& name)
{
    return std::find(names.begin(), names.end(), name) != names.end();
}

} // namespace

std::string splash_bundled_dir() { return (fs::path(resources_dir()) / "splash").string(); }

std::string splash_dir() { return (fs::path(data_dir()) / "splash").string(); }

void seed_splash_dir(AppConfig& config)
{
    const fs::path            dir(splash_dir());
    boost::system::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        BOOST_LOG_TRIVIAL(warning) << "Splash: cannot create " << dir.string() << ": " << ec.message();
        return;
    }

    std::vector<std::string> seeded;
    const std::string        stored = config.get("splash_seeded");
    if (!stored.empty())
        boost::split(seeded, stored, [](char c) { return c == ';'; });

    bool changed = false;
    for (const fs::path& file : gif_files(splash_bundled_dir())) {
        const std::string name = file.stem().string();
        if (contains(seeded, name))
            continue;
        const fs::path target = dir / file.filename();
        if (!fs::exists(target, ec)) {
            fs::copy_file(file, target, ec);
            if (ec) {
                BOOST_LOG_TRIVIAL(warning) << "Splash: cannot copy " << file.string() << ": " << ec.message();
                continue; // try again next time
            }
        }
        seeded.push_back(name);
        changed = true;
    }
    if (changed)
        config.set("splash_seeded", boost::join(seeded, ";"));
}

std::vector<std::string> splash_names()
{
    std::vector<std::string> names = names_of(gif_files(splash_dir()));
    names.erase(std::unique(names.begin(), names.end()), names.end());
    return names;
}

SplashSource splash_source(const std::string& key)
{
    SplashSource source;
    if (key.empty() || key == splash_classic_key() || key == "." || key == ".." || fs::path(key) != fs::path(key).filename())
        return source;
    for (const fs::path& file : gif_files(splash_dir())) {
        if (file.stem().string() == key) {
            source.gif_path = file.string();
            source.darken   = !contains(names_of(gif_files(splash_bundled_dir())), key);
            break;
        }
    }
    return source;
}

} // namespace GUI
} // namespace Slic3r

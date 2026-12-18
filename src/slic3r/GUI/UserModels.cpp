#include "UserModels.hpp"

#include <boost/algorithm/string/predicate.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/system/error_code.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Slic3r { namespace GUI { namespace UserModels {

namespace fs = boost::filesystem;

namespace {

bool is_hidden(const fs::path& path) { return boost::starts_with(path.filename().string(), "."); }

// Sorts by name ignoring ASCII case, so "bracket.stl" and "Bracket_v2.stl" sit together whatever case they were saved in.
// Non-ASCII bytes of UTF-8 names compare as they are, which keeps the order stable.
bool label_less(const std::string& a, const std::string& b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
        return std::tolower(x) < std::tolower(y);
    });
}

// The file name without its extension. For a multi-part extension such as ".zip.amf" the whole extension is dropped.
std::string label_of(const fs::path& file, const std::vector<std::string_view>& extensions)
{
    const std::string name = file.filename().string();
    for (const std::string_view ext : extensions)
        if (boost::iends_with(name, ext))
            return name.substr(0, name.size() - ext.size());
    return file.stem().string();
}

} // namespace

bool is_model_file(const fs::path& file, const std::vector<std::string_view>& extensions)
{
    const std::string name = file.filename().string();
    if (name.empty() || is_hidden(file))
        return false;
    return std::any_of(extensions.begin(), extensions.end(),
                       [&name](std::string_view ext) { return name.size() > ext.size() && boost::iends_with(name, ext); });
}

Listing list_folder(const fs::path& folder, const std::vector<std::string_view>& extensions, bool with_subfolders)
{
    Listing listing;
    listing.path  = folder;
    listing.label = folder.filename().string();

    // Every filesystem call takes an error_code: a folder on a removed drive or without read access lists nothing
    // instead of throwing out of a menu handler.
    boost::system::error_code ec;
    if (!fs::is_directory(folder, ec))
        return listing;

    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& path = it->path();
        if (is_hidden(path))
            continue;
        boost::system::error_code type_ec;
        if (with_subfolders && fs::is_directory(path, type_ec)) {
            // One level only: deeper folders would make menus nested past what is comfortable to navigate.
            Listing sub = list_folder(path, extensions, false);
            if (!sub.models.empty())
                listing.folders.push_back(std::move(sub));
        } else if (fs::is_regular_file(path, type_ec) && is_model_file(path, extensions)) {
            listing.models.push_back({path, label_of(path, extensions)});
        }
    }

    std::sort(listing.models.begin(), listing.models.end(), [](const Model& a, const Model& b) { return label_less(a.label, b.label); });
    std::sort(listing.folders.begin(), listing.folders.end(),
              [](const Listing& a, const Listing& b) { return label_less(a.label, b.label); });
    return listing;
}

}}} // namespace Slic3r::GUI::UserModels

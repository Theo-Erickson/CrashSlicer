#pragma once

#include <boost/filesystem/path.hpp>

#include <string>
#include <string_view>
#include <vector>

// The user models folder: a folder the user picks in Preferences whose model files the "Add User Models" submenu of the
// 3D view's context menus lists, so models printed again and again are one click away instead of a file dialog each
// time. This file reads the folder; it has no wxWidgets dependency so the listing can be unit tested. The menu itself is
// built in GUI_Factories.cpp.
namespace Slic3r { namespace GUI { namespace UserModels {

// The app configuration key of the folder. Empty, the default, turns the feature off: the submenu is not shown.
inline constexpr const char* FOLDER_KEY = "user_models_folder";
// The app configuration key of the most model files the submenu lists per folder before it offers to open the folder.
// AppConfig::set_defaults() stores its default.
inline constexpr const char* MAX_ITEMS_KEY = "user_models_max_items";

// A model file in the folder, with the name the menu shows for it.
struct Model
{
    boost::filesystem::path path;
    std::string             label; // the file name without its extension, UTF-8 (the app sets nowide_filesystem())
};

// A folder's model files and, one level down, its subfolders' model files. Both are sorted by name, ignoring case.
struct Listing
{
    boost::filesystem::path path;
    std::string             label;   // the folder's name, UTF-8
    std::vector<Model>      models;
    std::vector<Listing>    folders; // subfolders that hold at least one model file; empty below the first level
};

// Whether `file`'s name ends in one of `extensions` (".stl", ".zip.amf", ...), ignoring case. A name that is only an
// extension (".stl") or that starts with a dot is a hidden file and never a model.
bool is_model_file(const boost::filesystem::path& file, const std::vector<std::string_view>& extensions);

// The model files of `folder` that is_model_file() accepts, and its subfolders' when `with_subfolders` is set. Hidden
// files and folders (a leading dot) are skipped, and a folder that does not exist or cannot be read lists nothing.
// Reading is synchronous: the folder is expected to hold tens of files, not thousands.
Listing list_folder(const boost::filesystem::path& folder, const std::vector<std::string_view>& extensions, bool with_subfolders = true);

// The PNG the menu shows as `model`'s icon, as its encoded bytes, or empty where it has none. A PNG beside the model with
// the same name ("bracket.png" for "bracket.stl") comes first, so any model can be given a picture; then the thumbnail a
// 3MF holds, the one OrcaSlicer and Bambu Studio save ("Metadata/plate_1.png") or the 3MF standard's
// ("Metadata/thumbnail.png"). Nothing is written: the folder is the user's.
std::string read_thumbnail(const Model& model);

}}} // namespace Slic3r::GUI::UserModels

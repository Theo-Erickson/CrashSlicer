# CrashSlicer: writes each feature's last-changed date, from git, into a header the Features hub compiles in.
# Run with: cmake -DSOURCE_DIR=<repo> -DOUTPUT=<header> -P CrashSlicerFeatureDates.cmake
#
# Reads resources/crashslicer/features.json. A feature's date is the newer of:
#   - the newest commit touching its "paths", the files that are its own;
#   - the newest commit that adds or removes a line matching "shared.lines", a regular expression, in "shared.paths", files
#     it shares with other work (git log -G). Keep those files small: git diffs every commit that touched them. CMake
#     can't pass on a ";" or an unmatched "[" in the expression.
# Merge commits don't count. Upstream commits do when they touch these files or lines, so keep both specific to the
# feature.
#
# Outside a repository, a crashslicer_feature_dates.hpp beside this script is used as it is: the Flatpak build, which gets
# no .git, has one written beforehand (.github/workflows/build_flatpak.yml).
#
# Without git, outside a repository or in a shallow clone (whose oldest commit seems to touch every file), every date is ""
# and the hub shows "unknown". It never fails the build. The dates are looked up again only when HEAD, the manifest, this
# script or the clone's depth changed, and the header is rewritten only when its text changes, so an unchanged tree rebuilds
# nothing.

set(_manifest "${SOURCE_DIR}/resources/crashslicer/features.json")
set(_json "")
if (EXISTS "${_manifest}")
    file(READ "${_manifest}" _json)
endif ()
# string(JSON) needs CMake 3.19, newer than the project's minimum.
if (CMAKE_VERSION VERSION_LESS 3.19)
    message(STATUS "CrashSlicer feature dates: CMake 3.19 or newer is needed; the dates will be unknown")
    set(_json "")
endif ()
find_package(Git QUIET)

set(_head "")
if (GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD WORKING_DIRECTORY "${SOURCE_DIR}"
                    OUTPUT_VARIABLE _head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --is-shallow-repository WORKING_DIRECTORY "${SOURCE_DIR}"
                    OUTPUT_VARIABLE _shallow OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif ()
set(_ready "${CMAKE_CURRENT_LIST_DIR}/crashslicer_feature_dates.hpp")
if (_head STREQUAL "" AND EXISTS "${_ready}")
    configure_file("${_ready}" "${OUTPUT}" COPYONLY)
    return()
endif ()
file(READ "${CMAKE_CURRENT_LIST_FILE}" _self)
string(SHA256 _stamp "${_head}\n${_shallow}\n${_json}\n${_self}")
set(_stamp_file "${OUTPUT}.stamp")
if (EXISTS "${OUTPUT}" AND EXISTS "${_stamp_file}")
    file(READ "${_stamp_file}" _old_stamp)
    if (_old_stamp STREQUAL _stamp)
        return()
    endif ()
endif ()

# The date of the newest non-merge commit that `git log` finds with the arguments given, or "".
function (newest_commit_date out)
    set(_found "")
    execute_process(COMMAND "${GIT_EXECUTABLE}" log -1 --no-merges --no-show-signature --format=%cs ${ARGN}
                    WORKING_DIRECTORY "${SOURCE_DIR}"
                    OUTPUT_VARIABLE _found OUTPUT_STRIP_TRAILING_WHITESPACE
                    RESULT_VARIABLE _rc ERROR_QUIET)
    if (NOT _rc EQUAL 0 OR NOT _found MATCHES "^[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]$")
        set(_found "")
    endif ()
    set(${out} "${_found}" PARENT_SCOPE)
endfunction ()

# The strings of the JSON array at the member path given after `out`, as a list; empty when there is none.
function (json_strings out)
    set(_list "")
    string(JSON _length ERROR_VARIABLE _err LENGTH "${_json}" ${ARGN})
    if (NOT _err AND _length GREATER 0)
        math(EXPR _last "${_length} - 1")
        foreach (_j RANGE ${_last})
            string(JSON _item ERROR_VARIABLE _err GET "${_json}" ${ARGN} ${_j})
            if (NOT _err)
                list(APPEND _list "${_item}")
            endif ()
        endforeach ()
    endif ()
    set(${out} "${_list}" PARENT_SCOPE)
endfunction ()

set(_body "")
set(_count 0)
if (_json)
    string(JSON _count ERROR_VARIABLE _json_error LENGTH "${_json}")
    if (_json_error)
        message(WARNING "CrashSlicer feature dates: ${_manifest}: ${_json_error}")
        set(_count 0)
    endif ()
endif ()
if (_count GREATER 0)
    math(EXPR _last_feature "${_count} - 1")
    foreach (_i RANGE ${_last_feature})
        string(JSON _id ERROR_VARIABLE _err GET "${_json}" ${_i} id)
        if (_err)
            continue()
        endif ()
        set(_date "")
        if (GIT_FOUND AND NOT _shallow STREQUAL "true")
            json_strings(_paths ${_i} paths)
            if (_paths)
                newest_commit_date(_date -- ${_paths})
            endif ()
            json_strings(_shared ${_i} shared paths)
            string(JSON _lines ERROR_VARIABLE _err GET "${_json}" ${_i} shared lines)
            if (_shared AND NOT _err)
                newest_commit_date(_shared_date "-G${_lines}" -- ${_shared})
                if (_shared_date STRGREATER _date)
                    set(_date "${_shared_date}")
                endif ()
            endif ()
        endif ()
        string(APPEND _body "    {\"${_id}\", \"${_date}\"},\n")
    endforeach ()
endif ()

set(_text "#pragma once\n// Generated by cmake/CrashSlicerFeatureDates.cmake from resources/crashslicer/features.json. Do not edit.\nnamespace Slic3r { namespace GUI { namespace cs { namespace generated {\nstruct FeatureDate { const char* id; const char* date; };\ninline constexpr FeatureDate kFeatureDates[] = {\n${_body}    {nullptr, nullptr}\n};\n}}}}\n")
set(_old "")
if (EXISTS "${OUTPUT}")
    file(READ "${OUTPUT}" _old)
endif ()
if (NOT _old STREQUAL _text)
    file(WRITE "${OUTPUT}" "${_text}")
endif ()
file(WRITE "${_stamp_file}" "${_stamp}")

/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#ifndef DIGESTPP_FILEHASHER_GLOB_HPP
#define DIGESTPP_FILEHASHER_GLOB_HPP

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace filehasher
{

// Lossless path <-> UTF-8 conversion (UTF-16 via char8_t on Windows, native bytes on POSIX).
std::filesystem::path path_from_utf8(std::string_view utf8);
std::string path_to_utf8(const std::filesystem::path& p);

// Match a single filename/path segment against a glob mask (*, ?, [..]).
// On Windows, matching is case-insensitive and "*.*" matches all files (including extensionless ones).
bool match_glob_segment(std::string_view pattern, std::string_view text);

struct expanded_target
{
	bool is_stdin = false;
	std::filesystem::path fs_path;
	std::string display_name;
};

struct expand_options
{
	bool recursive = false;
	bool follow_symlinks = false;
	std::vector<std::string> includes;
	std::vector<std::string> excludes;
};

struct expand_result
{
	std::vector<expanded_target> targets;
	std::vector<std::string> errors;
};

// Expand CLI file arguments (literal files, directories, and native wildcard masks).
expand_result expand_inputs(
	const std::vector<std::string>& inputs,
	const expand_options& opts);

} // namespace filehasher

#endif // DIGESTPP_FILEHASHER_GLOB_HPP

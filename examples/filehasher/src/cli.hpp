/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#ifndef DIGESTPP_FILEHASHER_CLI_HPP
#define DIGESTPP_FILEHASHER_CLI_HPP

#include "algorithms.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace filehasher
{

struct cli_options
{
	std::optional<std::string> algorithm;
	std::optional<size_t> length_bits;
	bool binary = false;
	bool text = false;
	bool check = false;
	bool tag = false;
	bool zero = false;
	bool recursive = false;
	bool follow_symlinks = false;
	bool quiet = false;
	bool status_only = false;
	bool warn = false;
	bool strict = false;
	bool ignore_missing = false;
	bool list_algorithms = false;
	bool show_help = false;
	bool show_version = false;
	std::optional<std::string> output_file;
	std::vector<std::string> includes;
	std::vector<std::string> excludes;
	algorithm_params params;
	std::vector<std::string> inputs;
};

std::expected<cli_options, std::string> parse_cli(std::span<const std::string> args);

std::string format_help(std::string_view program_name);
std::string format_version();
std::string format_algorithm_list();

} // namespace filehasher

#endif // DIGESTPP_FILEHASHER_CLI_HPP

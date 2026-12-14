/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#include "hasher_app.hpp"
#include "algorithms.hpp"
#include "glob.hpp"

#include <digestpp/hasher.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace filehasher
{

namespace
{

constexpr size_t kBufferSize = 256 * 1024;

void ensure_binary_stdin(std::istream& in)
{
#ifdef _WIN32
	if (&in == &std::cin)
	{
		static bool done = false;
		if (!done)
		{
			_setmode(_fileno(stdin), _O_BINARY);
			done = true;
		}
	}
#else
	(void)in;
#endif
}

void ensure_binary_stdout(std::ostream& out)
{
#ifdef _WIN32
	if (&out == &std::cout)
	{
		static bool done = false;
		if (!done)
		{
			_setmode(_fileno(stdout), _O_BINARY);
			done = true;
		}
	}
#else
	(void)out;
#endif
}

bool is_hex_string(std::string_view s) noexcept
{
	if (s.size() < 2 || (s.size() % 2) != 0)
		return false;
	for (unsigned char c : s)
	{
		if (!std::isxdigit(c))
			return false;
	}
	return true;
}

std::string to_lower_hex(std::string_view s)
{
	std::string out;
	out.reserve(s.size());
	for (unsigned char c : s)
		out.push_back(static_cast<char>(std::tolower(c)));
	return out;
}

bool needs_gnu_escape(std::string_view name) noexcept
{
#ifdef _WIN32
	return name.find_first_of("\n\r") != std::string_view::npos;
#else
	return name.find_first_of("\\\n\r") != std::string_view::npos;
#endif
}

std::string gnu_escape(std::string_view name)
{
	std::string out;
	out.reserve(name.size() + 4);
	for (char c : name)
	{
		switch (c)
		{
#ifndef _WIN32
		case '\\': out += "\\\\"; break;
#endif
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		default: out.push_back(c); break;
		}
	}
	return out;
}

std::expected<std::string, std::string> gnu_unescape(std::string_view name)
{
	std::string out;
	out.reserve(name.size());
	for (size_t i = 0; i < name.size(); ++i)
	{
		if (name[i] == '\\')
		{
			if (i + 1 >= name.size())
				return std::unexpected("trailing backslash in escaped filename");
			char next = name[++i];
			switch (next)
			{
			case '\\': out.push_back('\\'); break;
			case 'n': out.push_back('\n'); break;
			case 'r': out.push_back('\r'); break;
			default:
				return std::unexpected(std::format("unsupported escape sequence '\\{}'", next));
			}
		}
		else
		{
			out.push_back(name[i]);
		}
	}
	return out;
}

std::expected<std::string, std::string> hash_istream(
	std::istream& in,
	any_hasher& hasher,
	std::vector<unsigned char>& buffer)
{
	hasher.reset();
	while (true)
	{
		in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
		std::streamsize n = in.gcount();
		if (n > 0)
			hasher.absorb(std::span<const unsigned char>(buffer.data(), static_cast<size_t>(n)));
		if (in.bad())
			return std::unexpected("I/O error while reading input");
		if (in.eof())
			break;
		if (n == 0)
			return std::unexpected("I/O error while reading input");
	}
	return hasher.final_hex();
}

std::expected<std::string, std::string> hash_file_path(
	const std::filesystem::path& path,
	any_hasher& hasher,
	std::vector<unsigned char>& buffer,
	bool& not_found)
{
	not_found = false;
	std::error_code ec;
	auto st = std::filesystem::status(path, ec);
	if (ec || !std::filesystem::exists(st))
	{
		not_found = true;
		return std::unexpected("No such file or directory");
	}
	if (std::filesystem::is_directory(st))
		return std::unexpected("Is a directory");

	std::ifstream file(path, std::ios::in | std::ios::binary);
	if (!file)
		return std::unexpected("Failed to open file");

	return hash_istream(file, hasher, buffer);
}

struct parsed_checksum_line
{
	bool is_tag = false;
	std::string algo_tag;
	std::string expected_hex;
	std::string filename;
};

std::optional<parsed_checksum_line> parse_checksum_line(std::string_view raw_line)
{
	if (!raw_line.empty() && raw_line.back() == '\r')
		raw_line.remove_suffix(1);

	bool escaped = false;
	std::string_view line = raw_line;
	if (!line.empty() && line.front() == '\\')
	{
		escaped = true;
		line.remove_prefix(1);
	}

	// 1. Try BSD --tag format: "ALGO (filename) = hex"
	if (size_t open_paren = line.find(" ("); open_paren != std::string_view::npos && open_paren > 0)
	{
		if (size_t close_eq = line.rfind(") = "); close_eq != std::string_view::npos && close_eq > open_paren + 1)
		{
			std::string_view algo = line.substr(0, open_paren);
			std::string_view raw_name = line.substr(open_paren + 2, close_eq - (open_paren + 2));
			std::string_view hex = line.substr(close_eq + 4);
			if (algo.find_first_of(" \t") == std::string_view::npos && is_hex_string(hex))
			{
				std::string fname;
				if (escaped)
				{
					auto unesc = gnu_unescape(raw_name);
					if (!unesc)
						return std::nullopt;
					fname = std::move(*unesc);
				}
				else
				{
					fname = std::string(raw_name);
				}
				return parsed_checksum_line{true, std::string(algo), to_lower_hex(hex), std::move(fname)};
			}
		}
	}

	// 2. Try GNU coreutils format: "<hex>  <filename>" or "<hex> *<filename>" or "<hex>\t<filename>"
	size_t hex_end = 0;
	while (hex_end < line.size() && std::isxdigit(static_cast<unsigned char>(line[hex_end])))
		++hex_end;

	if (hex_end >= 2 && (hex_end % 2) == 0 && hex_end < line.size())
	{
		std::string_view hex = line.substr(0, hex_end);
		std::string_view rest = line.substr(hex_end);
		std::string_view raw_name;
		bool sep_ok = false;

		if (rest.size() >= 2 && rest[0] == ' ' && (rest[1] == ' ' || rest[1] == '*'))
		{
			raw_name = rest.substr(2);
			sep_ok = true;
		}
		else if (rest.size() >= 1 && rest[0] == '\t')
		{
			raw_name = rest.substr(1);
			sep_ok = true;
		}

		if (sep_ok && !raw_name.empty())
		{
			std::string fname;
			if (escaped)
			{
				auto unesc = gnu_unescape(raw_name);
				if (!unesc)
					return std::nullopt;
				fname = std::move(*unesc);
			}
			else
			{
				fname = std::string(raw_name);
			}
			return parsed_checksum_line{false, {}, to_lower_hex(hex), std::move(fname)};
		}
	}

	return std::nullopt;
}

int run_hash_mode(
	const cli_options& opts,
	std::string_view prog,
	std::istream& stdin_stream,
	std::ostream& stdout_stream,
	std::ostream& stderr_stream)
{
	auto hasher_res = create_hasher(*opts.algorithm, opts.length_bits, opts.params);
	if (!hasher_res)
	{
		std::println(stderr_stream, "{}: {}", prog, hasher_res.error());
		return 2;
	}
	std::unique_ptr<any_hasher> hasher = std::move(*hasher_res);

	std::ofstream out_file;
	std::ostream* out = &stdout_stream;
	if (opts.output_file)
	{
		out_file.open(path_from_utf8(*opts.output_file), std::ios::out | std::ios::binary | std::ios::trunc);
		if (!out_file)
		{
			std::println(stderr_stream, "{}: {}: Failed to open output file", prog, *opts.output_file);
			return 1;
		}
		out = &out_file;
	}
	else if (opts.zero)
	{
		ensure_binary_stdout(stdout_stream);
	}

	expand_options exp_opts{
		opts.recursive,
		opts.follow_symlinks,
		opts.includes,
		opts.excludes
	};
	expand_result expanded = expand_inputs(opts.inputs, exp_opts);

	bool had_error = false;
	for (const std::string& err : expanded.errors)
	{
		std::println(stderr_stream, "{}: {}", prog, err);
		had_error = true;
	}

	std::vector<unsigned char> buffer(kBufferSize);
	const char mode_char = opts.binary ? '*' : ' ';
	const char line_term = opts.zero ? '\0' : '\n';

	for (const auto& target : expanded.targets)
	{
		std::expected<std::string, std::string> digest;
		if (target.is_stdin)
		{
			ensure_binary_stdin(stdin_stream);
			digest = hash_istream(stdin_stream, *hasher, buffer);
		}
		else
		{
			bool unused_not_found = false;
			digest = hash_file_path(target.fs_path, *hasher, buffer, unused_not_found);
		}

		if (!digest)
		{
			std::println(stderr_stream, "{}: {}: {}", prog, target.display_name, digest.error());
			had_error = true;
			continue;
		}

		bool escaped = !opts.zero && needs_gnu_escape(target.display_name);
		std::string printed_name = escaped ? gnu_escape(target.display_name) : target.display_name;

		std::string line;
		if (opts.tag)
		{
			line = std::format("{}{} ({}) = {}{}",
				escaped ? "\\" : "",
				hasher->tag_name(),
				printed_name,
				*digest,
				line_term);
		}
		else
		{
			line = std::format("{}{} {}{}{}",
				escaped ? "\\" : "",
				*digest,
				mode_char,
				printed_name,
				line_term);
		}

		out->write(line.data(), static_cast<std::streamsize>(line.size()));
		if (!(*out))
		{
			std::println(stderr_stream, "{}: write error", prog);
			return 1;
		}
	}

	out->flush();
	if (!(*out))
	{
		std::println(stderr_stream, "{}: write error", prog);
		return 1;
	}

	return had_error ? 1 : 0;
}

int run_check_mode(
	const cli_options& opts,
	std::string_view prog,
	std::istream& stdin_stream,
	std::ostream& stdout_stream,
	std::ostream& stderr_stream)
{
	std::unique_ptr<any_hasher> explicit_hasher;
	if (opts.algorithm)
	{
		auto hasher_res = create_hasher(*opts.algorithm, opts.length_bits, opts.params);
		if (!hasher_res)
		{
			std::println(stderr_stream, "{}: {}", prog, hasher_res.error());
			return 2;
		}
		explicit_hasher = std::move(*hasher_res);
	}

	std::ofstream out_file;
	std::ostream* out = &stdout_stream;
	if (opts.output_file)
	{
		out_file.open(path_from_utf8(*opts.output_file), std::ios::out | std::ios::binary | std::ios::trunc);
		if (!out_file)
		{
			std::println(stderr_stream, "{}: {}: Failed to open output file", prog, *opts.output_file);
			return 1;
		}
		out = &out_file;
	}

	expand_options exp_opts{
		false,
		opts.follow_symlinks,
		{},
		{}
	};
	expand_result expanded = expand_inputs(opts.inputs, exp_opts);

	bool had_error = false;
	for (const std::string& err : expanded.errors)
	{
		std::println(stderr_stream, "{}: {}", prog, err);
		had_error = true;
	}

	std::map<std::string, std::unique_ptr<any_hasher>> tag_hasher_cache;
	std::vector<unsigned char> buffer(kBufferSize);

	auto verify_stream = [&](std::istream& in, std::string_view source_name)
	{
		size_t line_no = 0;
		size_t properly_formatted = 0;
		size_t malformed = 0;
		size_t mismatches = 0;
		size_t read_errors = 0;
		size_t verified_files = 0;
		bool missing_algo_error = false;

		std::string line;
		while (std::getline(in, line))
		{
			++line_no;
			std::string_view trimmed = line;
			if (!trimmed.empty() && trimmed.back() == '\r')
				trimmed.remove_suffix(1);
			if (trimmed.empty() || trimmed.front() == '#')
				continue;

			auto parsed = parse_checksum_line(line);
			if (!parsed)
			{
				++malformed;
				if (opts.warn && !opts.status_only)
					std::println(stderr_stream, "{}: {}: {}: improperly formatted checksum line", prog, source_name, line_no);
				continue;
			}

			any_hasher* active_hasher = nullptr;

			if (parsed->is_tag)
			{
				if (explicit_hasher)
				{
					auto check_tag = create_hasher(parsed->algo_tag, std::nullopt, opts.params);
					if (!check_tag || (*check_tag)->tag_name() != explicit_hasher->tag_name())
					{
						++malformed;
						if (opts.warn && !opts.status_only)
						{
							std::println(stderr_stream, "{}: {}: {}: algorithm '{}' does not match requested '{}'",
								prog, source_name, line_no, parsed->algo_tag, explicit_hasher->tag_name());
						}
						continue;
					}
					active_hasher = explicit_hasher.get();
				}
				else
				{
					auto it = tag_hasher_cache.find(parsed->algo_tag);
					if (it == tag_hasher_cache.end())
					{
						auto created = create_hasher(parsed->algo_tag, std::nullopt, opts.params);
						if (!created)
						{
							++malformed;
							if (opts.warn && !opts.status_only)
							{
								std::println(stderr_stream, "{}: {}: {}: {}",
									prog, source_name, line_no, created.error());
							}
							continue;
						}
						it = tag_hasher_cache.emplace(parsed->algo_tag, std::move(*created)).first;
					}
					active_hasher = it->second.get();
				}
			}
			else
			{
				if (!explicit_hasher)
				{
					++malformed;
					missing_algo_error = true;
					if (!opts.status_only)
					{
						std::println(stderr_stream, "{}: {}: {}: algorithm required for non-tag checksum line; specify -a <algorithm>",
							prog, source_name, line_no);
					}
					continue;
				}
				active_hasher = explicit_hasher.get();
			}

			if (parsed->expected_hex.size() != active_hasher->output_bits() / 4)
			{
				++malformed;
				if (opts.warn && !opts.status_only)
				{
					std::println(stderr_stream, "{}: {}: {}: digest length {} does not match expected {} hex chars for {}",
						prog, source_name, line_no,
						parsed->expected_hex.size(), active_hasher->output_bits() / 4, active_hasher->tag_name());
				}
				continue;
			}

			++properly_formatted;

			bool not_found = false;
			std::expected<std::string, std::string> actual;
			if (parsed->filename == "-")
			{
				ensure_binary_stdin(stdin_stream);
				actual = hash_istream(stdin_stream, *active_hasher, buffer);
			}
			else
			{
				actual = hash_file_path(path_from_utf8(parsed->filename), *active_hasher, buffer, not_found);
			}

			if (!actual)
			{
				if (not_found && opts.ignore_missing)
					continue;
				++read_errors;
				if (!opts.status_only)
				{
					std::println(stderr_stream, "{}: {}: {}", prog, parsed->filename, actual.error());
					std::string msg = std::format("{}: FAILED open or read\n", parsed->filename);
					out->write(msg.data(), static_cast<std::streamsize>(msg.size()));
				}
				continue;
			}

			++verified_files;
			bool ok = digestpp::constant_time_equal(*actual, parsed->expected_hex);
			if (ok)
			{
				if (!opts.quiet && !opts.status_only)
				{
					std::string msg = std::format("{}: OK\n", parsed->filename);
					out->write(msg.data(), static_cast<std::streamsize>(msg.size()));
				}
			}
			else
			{
				++mismatches;
				if (!opts.status_only)
				{
					std::string msg = std::format("{}: FAILED\n", parsed->filename);
					out->write(msg.data(), static_cast<std::streamsize>(msg.size()));
				}
			}
		}

		if (in.bad())
		{
			if (!opts.status_only)
				std::println(stderr_stream, "{}: {}: I/O error while reading checksum file", prog, source_name);
			had_error = true;
			return;
		}

		if (properly_formatted == 0)
		{
			if (!opts.status_only && !missing_algo_error)
				std::println(stderr_stream, "{}: {}: no properly formatted checksum lines found", prog, source_name);
			had_error = true;
			return;
		}

		if (opts.ignore_missing && verified_files == 0)
		{
			if (!opts.status_only)
				std::println(stderr_stream, "{}: {}: no file was verified", prog, source_name);
			had_error = true;
		}

		if (malformed > 0)
		{
			if (!opts.status_only)
			{
				std::println(stderr_stream, "{}: WARNING: {} {} improperly formatted",
					prog, malformed, malformed == 1 ? "line is" : "lines are");
			}
			if (opts.strict || missing_algo_error)
				had_error = true;
		}

		if (read_errors > 0)
		{
			if (!opts.status_only)
			{
				std::println(stderr_stream, "{}: WARNING: {} listed {} could not be read",
					prog, read_errors, read_errors == 1 ? "file" : "files");
			}
			had_error = true;
		}

		if (mismatches > 0)
		{
			if (!opts.status_only)
			{
				std::println(stderr_stream, "{}: WARNING: {} computed {} did NOT match",
					prog, mismatches, mismatches == 1 ? "checksum" : "checksums");
			}
			had_error = true;
		}
	};

	for (const auto& target : expanded.targets)
	{
		if (target.is_stdin)
		{
			verify_stream(stdin_stream, "standard input");
		}
		else
		{
			std::ifstream file(target.fs_path, std::ios::in | std::ios::binary);
			if (!file)
			{
				std::println(stderr_stream, "{}: {}: Failed to open checksum file", prog, target.display_name);
				had_error = true;
				continue;
			}
			verify_stream(file, target.display_name);
		}
	}

	out->flush();
	if (!(*out))
	{
		std::println(stderr_stream, "{}: write error", prog);
		return 1;
	}

	return had_error ? 1 : 0;
}

} // namespace

int execute(
	const cli_options& opts,
	std::string_view program_name,
	std::istream& stdin_stream,
	std::ostream& stdout_stream,
	std::ostream& stderr_stream)
{
	if (opts.show_help)
	{
		std::print(stdout_stream, "{}", format_help(program_name));
		return 0;
	}
	if (opts.show_version)
	{
		std::print(stdout_stream, "{}", format_version());
		return 0;
	}
	if (opts.list_algorithms)
	{
		std::print(stdout_stream, "{}", format_algorithm_list());
		return 0;
	}

	if (opts.check)
		return run_check_mode(opts, program_name, stdin_stream, stdout_stream, stderr_stream);
	return run_hash_mode(opts, program_name, stdin_stream, stdout_stream, stderr_stream);
}

int execute(const cli_options& opts, std::string_view program_name)
{
	return execute(opts, program_name, std::cin, std::cout, std::cerr);
}

} // namespace filehasher

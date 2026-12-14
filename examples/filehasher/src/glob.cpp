/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#include "glob.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <ranges>
#include <set>
#include <system_error>

namespace filehasher
{

namespace fs = std::filesystem;

std::filesystem::path path_from_utf8(std::string_view utf8)
{
#ifdef _WIN32
	std::u8string_view u8(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size());
	return fs::path(u8);
#else
	return fs::path(utf8);
#endif
}

std::string path_to_utf8(const std::filesystem::path& p)
{
#ifdef _WIN32
	std::u8string u8 = p.u8string();
	return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
#else
	return p.string();
#endif
}

namespace
{

char fold_char(char c) noexcept
{
#ifdef _WIN32
	return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
#else
	return c;
#endif
}

bool has_wildcards(std::string_view s) noexcept
{
	return s.find_first_of("*?[") != std::string_view::npos;
}

bool match_char_class(std::string_view pat, size_t& pi, char tc) noexcept
{
	// pat[pi] == '['
	size_t i = pi + 1;
	if (i >= pat.size())
		return false;

	bool negate = false;
	if (pat[i] == '!' || pat[i] == '^')
	{
		negate = true;
		++i;
	}

	char ftc = fold_char(tc);
	bool matched = false;
	bool first = true;
	while (i < pat.size() && (pat[i] != ']' || first))
	{
		first = false;
		if (i + 2 < pat.size() && pat[i + 1] == '-' && pat[i + 2] != ']')
		{
			char lo = fold_char(pat[i]);
			char hi = fold_char(pat[i + 2]);
			if (lo <= ftc && ftc <= hi)
				matched = true;
			i += 3;
		}
		else
		{
			if (fold_char(pat[i]) == ftc)
				matched = true;
			++i;
		}
	}

	if (i >= pat.size() || pat[i] != ']')
		return false; // unclosed bracket: treat '[' as literal elsewhere

	pi = i + 1;
	return negate ? !matched : matched;
}

bool matches_any(const std::vector<std::string>& masks, std::string_view name)
{
	return std::ranges::any_of(masks, [&](const std::string& m) {
		return match_glob_segment(m, name);
	});
}

bool file_allowed_by_filters(std::string_view filename, const expand_options& opts)
{
	if (!opts.excludes.empty() && matches_any(opts.excludes, filename))
		return false;
	if (!opts.includes.empty() && !matches_any(opts.includes, filename))
		return false;
	return true;
}

bool dir_excluded(std::string_view dirname, const expand_options& opts)
{
	return !opts.excludes.empty() && matches_any(opts.excludes, dirname);
}

std::string format_display_path(const fs::path& p, bool strip_dot_prefix)
{
	if (strip_dot_prefix)
	{
		auto it = p.begin();
		if (it != p.end() && *it == ".")
		{
			fs::path stripped;
			++it;
			for (; it != p.end(); ++it)
				stripped /= *it;
			return path_to_utf8(stripped);
		}
	}
	return path_to_utf8(p);
}

struct sorted_entry
{
	fs::path path;
	std::string name;
};

std::vector<sorted_entry> read_sorted_dir(const fs::path& dir, std::vector<std::string>& errors)
{
	std::vector<sorted_entry> entries;
	std::error_code ec;
	fs::directory_iterator it(dir, ec);
	if (ec)
	{
		errors.push_back(std::format("{}: {}", path_to_utf8(dir), ec.message()));
		return entries;
	}
	for (; !ec && it != fs::directory_iterator(); it.increment(ec))
	{
		fs::path p = it->path();
		entries.push_back(sorted_entry{p, path_to_utf8(p.filename())});
	}
	if (ec)
		errors.push_back(std::format("{}: {}", path_to_utf8(dir), ec.message()));

	std::ranges::sort(entries, {}, &sorted_entry::name);
	return entries;
}

class walker
{
public:
	walker(const expand_options& opts, expand_result& out)
		: opts_(opts), out_(out)
	{}

	void walk_directory_recursive(
		const fs::path& dir,
		bool strip_dot_prefix,
		const std::string* required_filename_mask)
	{
		std::set<fs::path> visited_dirs;
		if (opts_.follow_symlinks)
		{
			std::error_code ec;
			fs::path canon = fs::weakly_canonical(dir, ec);
			if (!ec)
				visited_dirs.insert(std::move(canon));
		}
		walk_dir_impl(dir, strip_dot_prefix, required_filename_mask, visited_dirs);
	}

	void expand_pattern(
		const fs::path& base_dir,
		bool strip_dot_prefix,
		const std::vector<std::string>& segments,
		std::vector<expanded_target>& matched)
	{
		std::set<fs::path> visited_dirs;
		std::set<std::string> seen_display;
		match_segments(base_dir, strip_dot_prefix, segments, 0, visited_dirs, seen_display, matched);
	}

private:
	void walk_dir_impl(
		const fs::path& dir,
		bool strip_dot_prefix,
		const std::string* required_filename_mask,
		std::set<fs::path>& visited_dirs)
	{
		auto entries = read_sorted_dir(dir, out_.errors);
		for (const auto& entry : entries)
		{
			std::error_code ec;
			fs::file_status st = opts_.follow_symlinks
				? fs::status(entry.path, ec)
				: fs::symlink_status(entry.path, ec);
			if (ec)
			{
				out_.errors.push_back(std::format("{}: {}", path_to_utf8(entry.path), ec.message()));
				continue;
			}

			if (fs::is_directory(st))
			{
				if (dir_excluded(entry.name, opts_))
					continue;
				if (opts_.follow_symlinks)
				{
					fs::path canon = fs::weakly_canonical(entry.path, ec);
					if (!ec)
					{
						if (!visited_dirs.insert(canon).second)
							continue; // prevent symlink cycle
					}
				}
				walk_dir_impl(entry.path, strip_dot_prefix, required_filename_mask, visited_dirs);
			}
			else if (fs::is_regular_file(st))
			{
				if (required_filename_mask && !match_glob_segment(*required_filename_mask, entry.name))
					continue;
				if (!file_allowed_by_filters(entry.name, opts_))
					continue;
				out_.targets.push_back(expanded_target{
					false,
					entry.path,
					format_display_path(entry.path, strip_dot_prefix)
				});
			}
		}
	}

	void match_segments(
		const fs::path& cur_dir,
		bool strip_dot_prefix,
		const std::vector<std::string>& segments,
		size_t idx,
		std::set<fs::path>& visited_dirs,
		std::set<std::string>& seen_display,
		std::vector<expanded_target>& matched)
	{
		if (idx >= segments.size())
			return;

		const std::string& seg = segments[idx];
		const bool is_last = (idx + 1 == segments.size());

		// Handle recursive "**" glob segment
		if (seg == "**")
		{
			if (!is_last)
				match_segments(cur_dir, strip_dot_prefix, segments, idx + 1, visited_dirs, seen_display, matched);

			auto entries = read_sorted_dir(cur_dir, out_.errors);
			for (const auto& entry : entries)
			{
				std::error_code ec;
				fs::file_status st = opts_.follow_symlinks
					? fs::status(entry.path, ec)
					: fs::symlink_status(entry.path, ec);
				if (ec)
					continue;

				if (fs::is_directory(st))
				{
					if (dir_excluded(entry.name, opts_))
						continue;
					if (opts_.follow_symlinks)
					{
						fs::path canon = fs::weakly_canonical(entry.path, ec);
						if (!ec && !visited_dirs.insert(canon).second)
							continue;
					}
					match_segments(entry.path, strip_dot_prefix, segments, idx, visited_dirs, seen_display, matched);
				}
				else if (is_last && fs::is_regular_file(st))
				{
					if (!file_allowed_by_filters(entry.name, opts_))
						continue;
					std::string disp = format_display_path(entry.path, strip_dot_prefix);
					if (seen_display.insert(disp).second)
						matched.push_back(expanded_target{false, entry.path, std::move(disp)});
				}
			}
			return;
		}

		// Optimization: literal path segment without wildcards
		if (!has_wildcards(seg))
		{
			fs::path next = cur_dir / path_from_utf8(seg);
			std::error_code ec;
			fs::file_status st = fs::status(next, ec);
			if (ec || !fs::exists(st))
				return;

			if (is_last)
			{
				if (fs::is_regular_file(st) && file_allowed_by_filters(seg, opts_))
				{
					std::string disp = format_display_path(next, strip_dot_prefix);
					if (seen_display.insert(disp).second)
						matched.push_back(expanded_target{false, next, std::move(disp)});
				}
			}
			else if (fs::is_directory(st) && !dir_excluded(seg, opts_))
			{
				match_segments(next, strip_dot_prefix, segments, idx + 1, visited_dirs, seen_display, matched);
			}
			return;
		}

		// Wildcard segment: enumerate cur_dir
		auto entries = read_sorted_dir(cur_dir, out_.errors);
		for (const auto& entry : entries)
		{
			if (!match_glob_segment(seg, entry.name))
				continue;

			std::error_code ec;
			fs::file_status st = is_last
				? fs::status(entry.path, ec)
				: (opts_.follow_symlinks ? fs::status(entry.path, ec) : fs::symlink_status(entry.path, ec));
			if (ec)
				continue;

			if (is_last)
			{
				if (fs::is_regular_file(st))
				{
					if (!file_allowed_by_filters(entry.name, opts_))
						continue;
					std::string disp = format_display_path(entry.path, strip_dot_prefix);
					if (seen_display.insert(disp).second)
						matched.push_back(expanded_target{false, entry.path, std::move(disp)});
				}
				else if (fs::is_directory(st) && opts_.recursive && !dir_excluded(entry.name, opts_))
				{
					// e.g. `filehasher -r sub*` recurses into matched subdirectories
					walk_directory_recursive(entry.path, strip_dot_prefix, nullptr);
				}
			}
			else if (fs::is_directory(st))
			{
				if (dir_excluded(entry.name, opts_))
					continue;
				match_segments(entry.path, strip_dot_prefix, segments, idx + 1, visited_dirs, seen_display, matched);
			}
		}
	}

	const expand_options& opts_;
	expand_result& out_;
};

} // namespace

bool match_glob_segment(std::string_view pattern, std::string_view text)
{
#ifdef _WIN32
	// Native Windows cmd.exe / FindFirstFileW convention: "*.*" matches all files,
	// including files with no extension (e.g. README, Makefile).
	if (pattern == "*.*")
		return true;
#endif

	size_t pi = 0;
	size_t ti = 0;
	size_t star_pi = std::string_view::npos;
	size_t star_ti = 0;

	while (ti < text.size())
	{
		if (pi < pattern.size() && pattern[pi] == '*')
		{
			star_pi = pi++;
			star_ti = ti;
		}
		else if (pi < pattern.size() && pattern[pi] == '?')
		{
			++pi;
			++ti;
		}
		else if (pi < pattern.size() && pattern[pi] == '[')
		{
			size_t next_pi = pi;
			if (match_char_class(pattern, next_pi, text[ti]))
			{
				pi = next_pi;
				++ti;
			}
			else if (next_pi == pi && fold_char('[') == fold_char(text[ti]))
			{
				// Unclosed '[' treated literally
				++pi;
				++ti;
			}
			else if (star_pi != std::string_view::npos)
			{
				pi = star_pi + 1;
				ti = ++star_ti;
			}
			else
			{
				return false;
			}
		}
		else if (pi < pattern.size() && fold_char(pattern[pi]) == fold_char(text[ti]))
		{
			++pi;
			++ti;
		}
		else if (star_pi != std::string_view::npos)
		{
			pi = star_pi + 1;
			ti = ++star_ti;
		}
		else
		{
			return false;
		}
	}

	while (pi < pattern.size() && pattern[pi] == '*')
		++pi;

	return pi == pattern.size();
}

expand_result expand_inputs(
	const std::vector<std::string>& inputs,
	const expand_options& opts)
{
	expand_result result;
	if (inputs.empty())
	{
		result.targets.push_back(expanded_target{true, {}, "-"});
		return result;
	}

	walker w(opts, result);

	for (const std::string& raw : inputs)
	{
		if (raw == "-")
		{
			result.targets.push_back(expanded_target{true, {}, "-"});
			continue;
		}

		fs::path p = path_from_utf8(raw);
		std::error_code ec;
		fs::file_status st = fs::status(p, ec);

		// If the path exists verbatim on disk (even if its name contains '['), handle directly.
		if (!ec && fs::exists(st))
		{
			if (fs::is_directory(st))
			{
				if (opts.recursive)
				{
					w.walk_directory_recursive(p, false, nullptr);
				}
				else
				{
					result.errors.push_back(std::format("{}: Is a directory", raw));
				}
			}
			else
			{
				result.targets.push_back(expanded_target{false, p, raw});
			}
			continue;
		}

		// If there are no wildcard characters, report missing file/directory.
		if (!has_wildcards(raw))
		{
			result.errors.push_back(std::format("{}: {}", raw,
				ec ? ec.message() : "No such file or directory"));
			continue;
		}

		// Split path into static wildcard-free base directory + remaining pattern segments.
		fs::path base_dir;
		std::vector<std::string> segments;
		bool in_pattern = false;

		for (const auto& part : p)
		{
			std::string part_str = path_to_utf8(part);
			if (part_str.empty())
				continue;
			if (!in_pattern && !has_wildcards(part_str))
			{
				base_dir /= part;
			}
			else
			{
				in_pattern = true;
				segments.push_back(std::move(part_str));
			}
		}

		bool strip_dot_prefix = false;
		if (base_dir.empty())
		{
			base_dir = ".";
			strip_dot_prefix = true;
		}

		std::error_code base_ec;
		if (!fs::is_directory(base_dir, base_ec))
		{
			result.errors.push_back(std::format("{}: No matching files", raw));
			continue;
		}

		// With -r and a single filename mask (e.g. `-r *.cpp` or `-r dir/*.cpp` or `-r *.*`),
		// recursively walk base_dir and hash every matching file (matching rhash/Windows expectations).
		if (opts.recursive && segments.size() == 1 && segments[0] != "**")
		{
			size_t before = result.targets.size();
			w.walk_directory_recursive(base_dir, strip_dot_prefix, &segments[0]);
			if (result.targets.size() == before)
				result.errors.push_back(std::format("{}: No matching files", raw));
			continue;
		}

		std::vector<expanded_target> matched;
		size_t before_total = result.targets.size();
		w.expand_pattern(base_dir, strip_dot_prefix, segments, matched);
		for (auto& m : matched)
			result.targets.push_back(std::move(m));

		if (result.targets.size() == before_total)
			result.errors.push_back(std::format("{}: No matching files", raw));
	}

	return result;
}

} // namespace filehasher

/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#include "cli.hpp"

#include <charconv>
#include <format>

namespace filehasher
{

namespace
{

template <typename Int>
std::expected<Int, std::string> parse_positive_int(std::string_view opt, std::string_view val)
{
	if (val.empty())
		return std::unexpected(std::format("option '{}' requires a positive integer argument", opt));
	Int n = 0;
	const char* begin = val.data();
	const char* end = val.data() + val.size();
	auto [ptr, ec] = std::from_chars(begin, end, n);
	if (ec != std::errc{} || ptr != end || n == 0)
		return std::unexpected(std::format("invalid integer '{}' for option '{}'", val, opt));
	return n;
}

std::expected<size_t, std::string> parse_positive_size(std::string_view opt, std::string_view val)
{
	return parse_positive_int<size_t>(opt, val);
}

} // namespace

std::expected<cli_options, std::string> parse_cli(std::span<const std::string> args)
{
	cli_options opts;
	bool end_of_options = false;

	auto require_value = [&](size_t& idx, std::string_view opt, std::optional<std::string_view> attached)
		-> std::expected<std::string_view, std::string>
	{
		if (attached)
			return *attached;
		if (idx + 1 >= args.size())
			return std::unexpected(std::format("option '{}' requires an argument", opt));
		return std::string_view(args[++idx]);
	};

	auto assign_param = [&](std::optional<std::string>& target, std::string_view opt,
		size_t& idx, std::optional<std::string_view> attached) -> std::expected<void, std::string>
	{
		auto raw = require_value(idx, opt, attached);
		if (!raw)
			return std::unexpected(std::move(raw.error()));
		auto decoded = decode_param_value(*raw);
		if (!decoded)
			return std::unexpected(std::format("option '{}': {}", opt, decoded.error()));
		target = std::move(*decoded);
		return {};
	};

	for (size_t i = 1; i < args.size(); ++i)
	{
		std::string_view arg = args[i];
		if (end_of_options || arg == "-" || !arg.starts_with('-'))
		{
			opts.inputs.emplace_back(arg);
			continue;
		}
		if (arg == "--")
		{
			end_of_options = true;
			continue;
		}

		// Long options (--...)
		if (arg.starts_with("--"))
		{
			std::string_view name = arg;
			std::optional<std::string_view> attached;
			if (size_t eq = arg.find('='); eq != std::string_view::npos)
			{
				name = arg.substr(0, eq);
				attached = arg.substr(eq + 1);
			}

			auto reject_attached = [&]() -> std::expected<void, std::string> {
				if (attached)
					return std::unexpected(std::format("option '{}' does not take an argument", name));
				return {};
			};

			if (name == "--algorithm")
			{
				auto val = require_value(i, name, attached);
				if (!val) return std::unexpected(std::move(val.error()));
				opts.algorithm = std::string(*val);
			}
			else if (name == "--length" || name == "--bits")
			{
				auto val = require_value(i, name, attached);
				if (!val) return std::unexpected(std::move(val.error()));
				auto n = parse_positive_size(name, *val);
				if (!n) return std::unexpected(std::move(n.error()));
				opts.length_bits = *n;
			}
			else if (name == "--binary")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.binary = true;
				opts.text = false;
			}
			else if (name == "--text")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.text = true;
				opts.binary = false;
			}
			else if (name == "--check")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.check = true;
			}
			else if (name == "--tag")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.tag = true;
			}
			else if (name == "--zero")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.zero = true;
			}
			else if (name == "--recursive")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.recursive = true;
			}
			else if (name == "--follow")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.follow_symlinks = true;
			}
			else if (name == "--include")
			{
				auto val = require_value(i, name, attached);
				if (!val) return std::unexpected(std::move(val.error()));
				opts.includes.emplace_back(*val);
			}
			else if (name == "--exclude")
			{
				auto val = require_value(i, name, attached);
				if (!val) return std::unexpected(std::move(val.error()));
				opts.excludes.emplace_back(*val);
			}
			else if (name == "--output")
			{
				auto val = require_value(i, name, attached);
				if (!val) return std::unexpected(std::move(val.error()));
				opts.output_file = std::string(*val);
			}
			else if (name == "--quiet")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.quiet = true;
			}
			else if (name == "--status")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.status_only = true;
			}
			else if (name == "--warn")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.warn = true;
			}
			else if (name == "--strict")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.strict = true;
			}
			else if (name == "--ignore-missing")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.ignore_missing = true;
			}
			else if (name == "--list" || name == "--list-algorithms")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.list_algorithms = true;
			}
			else if (name == "--key")
			{
				if (auto ok = assign_param(opts.params.key, name, i, attached); !ok)
					return std::unexpected(std::move(ok.error()));
			}
			else if (name == "--salt")
			{
				if (auto ok = assign_param(opts.params.salt, name, i, attached); !ok)
					return std::unexpected(std::move(ok.error()));
			}
			else if (name == "--customization")
			{
				if (auto ok = assign_param(opts.params.customization, name, i, attached); !ok)
					return std::unexpected(std::move(ok.error()));
			}
			else if (name == "--personalization")
			{
				if (auto ok = assign_param(opts.params.personalization, name, i, attached); !ok)
					return std::unexpected(std::move(ok.error()));
			}
			else if (name == "--nonce")
			{
				if (auto ok = assign_param(opts.params.nonce, name, i, attached); !ok)
					return std::unexpected(std::move(ok.error()));
			}
			else if (name == "--function-name")
			{
				if (auto ok = assign_param(opts.params.function_name, name, i, attached); !ok)
					return std::unexpected(std::move(ok.error()));
			}
			else if (name == "--block-size")
			{
				auto val = require_value(i, name, attached);
				if (!val) return std::unexpected(std::move(val.error()));
				auto n = parse_positive_int<uint64_t>(name, *val);
				if (!n) return std::unexpected(std::move(n.error()));
				opts.params.block_size = *n;
			}
			else if (name == "--context")
			{
				if (auto ok = assign_param(opts.params.context, name, i, attached); !ok)
					return std::unexpected(std::move(ok.error()));
			}
			else if (name == "--help")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.show_help = true;
			}
			else if (name == "--version")
			{
				if (auto ok = reject_attached(); !ok) return std::unexpected(std::move(ok.error()));
				opts.show_version = true;
			}
			else
			{
				return std::unexpected(std::format("unrecognized option '{}'", name));
			}
			continue;
		}

		// Short options (-a, -rb, -aSHA256, etc.)
		for (size_t j = 1; j < arg.size(); ++j)
		{
			char ch = arg[j];
			auto rest_as_attached = [&]() -> std::optional<std::string_view> {
				if (j + 1 < arg.size())
				{
					std::string_view r = arg.substr(j + 1);
					j = arg.size(); // consume remainder of cluster
					return r;
				}
				return std::nullopt;
			};

			switch (ch)
			{
			case 'a':
			{
				auto val = require_value(i, "-a", rest_as_attached());
				if (!val) return std::unexpected(std::move(val.error()));
				opts.algorithm = std::string(*val);
				break;
			}
			case 'l':
			{
				auto val = require_value(i, "-l", rest_as_attached());
				if (!val) return std::unexpected(std::move(val.error()));
				auto n = parse_positive_size("-l", *val);
				if (!n) return std::unexpected(std::move(n.error()));
				opts.length_bits = *n;
				break;
			}
			case 'o':
			{
				auto val = require_value(i, "-o", rest_as_attached());
				if (!val) return std::unexpected(std::move(val.error()));
				opts.output_file = std::string(*val);
				break;
			}
			case 'b': opts.binary = true; opts.text = false; break;
			case 't': opts.text = true; opts.binary = false; break;
			case 'c': opts.check = true; break;
			case 'z': opts.zero = true; break;
			case 'r': opts.recursive = true; break;
			case 'L': opts.follow_symlinks = true; break;
			case 'w': opts.warn = true; break;
			case 'h': opts.show_help = true; break;
			case 'V': opts.show_version = true; break;
			default:
				return std::unexpected(std::format("invalid option -- '{}'", ch));
			}
		}
	}

	if (opts.show_help || opts.show_version || opts.list_algorithms)
		return opts;

	// Validate option combinations
	if (opts.tag && opts.text)
		return std::unexpected("--tag does not support --text mode");
	if (opts.tag && opts.check)
		return std::unexpected("--tag is meaningless when verifying checksums");
	if (opts.zero && opts.check)
		return std::unexpected("--zero is meaningless when verifying checksums");
	if (opts.recursive && opts.check)
		return std::unexpected("--recursive cannot be used with --check");
	if (!opts.check && (opts.quiet || opts.status_only || opts.warn || opts.strict || opts.ignore_missing))
		return std::unexpected("--quiet, --status, --warn, --strict, and --ignore-missing are meaningful only with --check");
	if (!opts.algorithm && !opts.check)
		return std::unexpected("missing required option -a/--algorithm (use --list to see supported algorithms)");
	if (!opts.algorithm && opts.length_bits)
		return std::unexpected("--length/--bits requires -a/--algorithm");

	return opts;
}

std::string format_help(std::string_view program_name)
{
	return std::format(
R"(Usage: {0} -a <algorithm> [OPTION]... [FILE|MASK]...
   or: {0} -c [-a <algorithm>] [OPTION]... [CHECKSUM_FILE]...

Print or check message digests using digestpp.
With no FILE, or when FILE is -, read standard input.

Algorithm options:
  -a, --algorithm <spec>     Hash/XOF algorithm (required unless auto-detected
                             from BSD --tag lines in -c mode). Supports inline
                             bit sizes like sha3-256, sha512/256, shake256/512.
  -l, --length, --bits <N>   Output digest length in bits (for variable-size
                             hashes and XOFs).
      --list                 List all supported algorithms and exit.

Optional algorithm parameters (use "hex:<digits>" for raw binary values):
      --key <val>            Key (BLAKE2, BLAKE3 [32B], KMAC, Skein)
      --salt <val>           Salt (BLAKE, BLAKE2, ECHO)
      --customization <val>  Customization string (cSHAKE, KMAC, ParallelHash, K12/M14, Ascon-CXOF)
      --personalization <v>  Personalization string (BLAKE2, Skein)
      --nonce <val>          Nonce (Skein)
      --function-name <val>  Function name (cSHAKE)
      --block-size <bytes>   Block size in bytes > 0 (ParallelHash, default 8192)
      --context <val>        Key-derivation context string (BLAKE3)

Output & traversal options:
  -b, --binary               Mark output in binary mode ('*')
  -t, --text                 Mark output in text mode (' ')
      --tag                  Create BSD-style checksum lines
  -z, --zero                 End each output line with NUL, disable escaping
  -r, --recursive            Recursively hash directories and matching masks
  -L, --follow               Follow symbolic links during recursive traversal
      --include <mask>       Include only files matching glob mask (repeatable)
      --exclude <mask>       Exclude files/dirs matching glob mask (repeatable)
  -o, --output <file>        Write output to FILE instead of stdout

Verification options (with -c/--check):
  -c, --check                Read checksums from FILEs and verify them
      --ignore-missing       Don't fail or report status for missing files
      --quiet                Don't print OK for each successfully verified file
      --status               Don't output anything; status code shows success
  -w, --warn                 Warn about improperly formatted checksum lines
      --strict               Exit non-zero for improperly formatted lines

General:
  -h, --help                 Display this help and exit
  -V, --version              Output version information and exit

Wildcards (*, ?, [..], **) and Windows masks (e.g. *.*, src\*.cpp) are expanded
natively on all platforms.
)",
		program_name);
}

std::string format_version()
{
	return "filehasher 1.0.0 (digestpp C++23 example)\n";
}

std::string format_algorithm_list()
{
	std::string out;
	out += std::format("{:<20} {:<6} {:<8} {:<22} {}\n",
		"Algorithm", "Kind", "Default", "Supported Sizes", "Optional Parameters");
	out += std::format("{:-<20} {:-<6} {:-<8} {:-<22} {:-<28}\n", "", "", "", "", "");
	for (const auto& info : list_algorithms())
	{
		out += std::format("{:<20} {:<6} {:<8} {:<22} {}\n",
			info.name, info.kind, info.default_bits, info.supported_sizes, info.optional_params);
	}
	return out;
}

} // namespace filehasher

/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#include "algorithms.hpp"

#include <digestpp/digestpp.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <exception>
#include <format>
#include <limits>
#include <utility>

namespace filehasher
{

namespace
{

std::string to_lower_ascii(std::string_view s)
{
	std::string out;
	out.reserve(s.size());
	for (unsigned char c : s)
		out.push_back(static_cast<char>(std::tolower(c)));
	return out;
}

std::string to_upper_tag(std::string_view s)
{
	std::string out;
	out.reserve(s.size());
	for (unsigned char c : s)
		out.push_back(c == '_' ? '-' : static_cast<char>(std::toupper(c)));
	return out;
}

std::string normalize_name(std::string_view s)
{
	std::string out;
	out.reserve(s.size());
	for (unsigned char c : s)
	{
		char lc = static_cast<char>(std::tolower(c));
		out.push_back(lc == '-' ? '_' : lc);
	}
	return out;
}

std::expected<size_t, std::string> parse_bits(std::string_view s)
{
	if (s.empty())
		return std::unexpected("empty output bit length");
	size_t val = 0;
	const char* begin = s.data();
	const char* end = s.data() + s.size();
	auto [ptr, ec] = std::from_chars(begin, end, val);
	if (ec != std::errc{} || ptr != end || val == 0)
		return std::unexpected(std::format("invalid output bit length '{}'", s));
	return val;
}

template <typename Hasher>
std::expected<void, std::string> apply_params(Hasher& h, std::string_view algo, const algorithm_params& params)
{
	if (params.key)
	{
		if constexpr (requires { h.set_key(*params.key); })
			h.set_key(*params.key);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --key", algo));
	}
	if (params.salt)
	{
		if constexpr (requires { h.set_salt(*params.salt); })
			h.set_salt(*params.salt);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --salt", algo));
	}
	if (params.customization)
	{
		if constexpr (requires { h.set_customization(*params.customization); })
			h.set_customization(*params.customization);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --customization", algo));
	}
	if (params.personalization)
	{
		if constexpr (requires { h.set_personalization(*params.personalization); })
			h.set_personalization(*params.personalization);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --personalization", algo));
	}
	if (params.nonce)
	{
		if constexpr (requires { h.set_nonce(*params.nonce); })
			h.set_nonce(*params.nonce);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --nonce", algo));
	}
	if (params.function_name)
	{
		if constexpr (requires { h.set_function_name(*params.function_name); })
			h.set_function_name(*params.function_name);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --function-name", algo));
	}
	if (params.block_size)
	{
		if constexpr (requires { h.set_block_size(*params.block_size); })
			h.set_block_size(*params.block_size);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --block-size", algo));
	}
	if (params.context)
	{
		if constexpr (requires { h.set_context(*params.context); })
			h.set_context(*params.context);
		else
			return std::unexpected(std::format("algorithm '{}' does not support --context", algo));
	}
	return {};
}

template <typename Hasher>
class typed_hasher final : public any_hasher
{
public:
	typed_hasher(Hasher h, size_t bits, std::string tag)
		: hasher_(std::move(h)), out_bits_(bits), tag_(std::move(tag))
	{}

	void reset() override
	{
		hasher_.reset();
	}

	void absorb(std::span<const unsigned char> data) override
	{
		if (!data.empty())
			hasher_.absorb(data.data(), data.size());
	}

	std::string final_hex() override
	{
		if constexpr (requires(Hasher& h, size_t n) { h.hexsqueeze(n); })
			return hasher_.hexsqueeze(out_bits_ / 8);
		else
			return hasher_.hexdigest();
	}

	std::string tag_name() const override
	{
		return tag_;
	}

	size_t output_bits() const noexcept override
	{
		return out_bits_;
	}

private:
	Hasher hasher_;
	size_t out_bits_;
	std::string tag_;
};

std::string format_tag(std::string_view canonical, size_t bits, bool fixed)
{
	std::string upper = to_upper_tag(canonical);
	if (fixed)
		return upper;
	if (canonical == "sha512" && bits == 512)
		return "SHA512";
	if (canonical == "sha3")
		return std::format("SHA3-{}", bits);
	return std::format("{}/{}", upper, bits);
}

using factory_fn = std::expected<std::unique_ptr<any_hasher>, std::string>(*)(
	std::optional<size_t> bits,
	const algorithm_params& params);

template <typename Hasher, size_t FixedBits>
std::expected<std::unique_ptr<any_hasher>, std::string> make_fixed(
	std::string_view canonical,
	std::optional<size_t> bits,
	const algorithm_params& params)
{
	if (bits && *bits != FixedBits)
	{
		return std::unexpected(std::format(
			"algorithm '{}' has fixed output size {} bits (requested {} bits)",
			canonical, FixedBits, *bits));
	}
	try
	{
		Hasher h;
		if (auto ok = apply_params(h, canonical, params); !ok)
			return std::unexpected(std::move(ok.error()));
		return std::make_unique<typed_hasher<Hasher>>(
			std::move(h), FixedBits, format_tag(canonical, FixedBits, true));
	}
	catch (const std::exception& e)
	{
		return std::unexpected(std::format("{}: {}", canonical, e.what()));
	}
}

template <typename Hasher, size_t DefaultBits>
std::expected<std::unique_ptr<any_hasher>, std::string> make_variable(
	std::string_view canonical,
	std::optional<size_t> bits,
	const algorithm_params& params)
{
	size_t actual_bits = bits.value_or(DefaultBits);
	try
	{
		Hasher h(actual_bits);
		if (auto ok = apply_params(h, canonical, params); !ok)
			return std::unexpected(std::move(ok.error()));
		return std::make_unique<typed_hasher<Hasher>>(
			std::move(h), actual_bits, format_tag(canonical, actual_bits, false));
	}
	catch (const std::exception& e)
	{
		return std::unexpected(std::format("{}: {}", canonical, e.what()));
	}
}

template <typename Hasher, size_t DefaultBits>
std::expected<std::unique_ptr<any_hasher>, std::string> make_xof(
	std::string_view canonical,
	std::optional<size_t> bits,
	const algorithm_params& params)
{
	size_t actual_bits = bits.value_or(DefaultBits);
	if (actual_bits == 0 || (actual_bits % 8) != 0)
	{
		return std::unexpected(std::format(
			"{}: output length must be a positive multiple of 8 bits (got {})",
			canonical, actual_bits));
	}
	try
	{
		Hasher h;
		if (auto ok = apply_params(h, canonical, params); !ok)
			return std::unexpected(std::move(ok.error()));
		return std::make_unique<typed_hasher<Hasher>>(
			std::move(h), actual_bits, format_tag(canonical, actual_bits, false));
	}
	catch (const std::exception& e)
	{
		return std::unexpected(std::format("{}: {}", canonical, e.what()));
	}
}

struct registry_entry
{
	algorithm_info info;
	factory_fn factory;
};

#define FH_FIXED(name, type, bits, params_desc) \
	registry_entry{ \
		algorithm_info{name, "hash", bits, #bits, params_desc}, \
		[](std::optional<size_t> b, const algorithm_params& p) { \
			return make_fixed<digestpp::type, bits>(name, b, p); \
		} \
	}

#define FH_VAR(name, type, def_bits, sizes_desc, params_desc) \
	registry_entry{ \
		algorithm_info{name, "hash", def_bits, sizes_desc, params_desc}, \
		[](std::optional<size_t> b, const algorithm_params& p) { \
			return make_variable<digestpp::type, def_bits>(name, b, p); \
		} \
	}

#define FH_XOF(name, type, def_bits, params_desc) \
	registry_entry{ \
		algorithm_info{name, "xof", def_bits, "arbitrary (step 8)", params_desc}, \
		[](std::optional<size_t> b, const algorithm_params& p) { \
			return make_xof<digestpp::type, def_bits>(name, b, p); \
		} \
	}

const auto& registry() noexcept
{
	static const std::array entries = {
		// Hash functions (32)
		FH_FIXED("ascon_hash", ascon_hash, 256, "-"),
		FH_VAR("blake", blake, 256, "224, 256, 384, 512", "salt"),
		FH_VAR("blake2b", blake2b, 512, "8-512 (step 8)", "key, salt, personalization"),
		FH_VAR("blake2s", blake2s, 256, "8-256 (step 8)", "key, salt, personalization"),
		FH_VAR("blake2bp", blake2bp, 512, "8-512 (step 8)", "key, salt, personalization"),
		FH_VAR("blake2sp", blake2sp, 256, "8-256 (step 8)", "key, salt, personalization"),
		FH_VAR("blake2xb", blake2xb, 512, "arbitrary (step 8)", "key, salt, personalization"),
		FH_VAR("blake2xs", blake2xs, 256, "arbitrary (step 8)", "key, salt, personalization"),
		FH_VAR("echo", echo, 256, "8-512 (step 8)", "salt"),
		FH_VAR("esch", esch, 256, "256, 384", "-"),
		FH_VAR("groestl", groestl, 256, "8-512 (step 8)", "-"),
		FH_VAR("jh", jh, 256, "8-512 (step 8)", "-"),
		FH_VAR("kmac128", kmac128, 256, "arbitrary (step 8)", "key, customization"),
		FH_VAR("kmac256", kmac256, 512, "arbitrary (step 8)", "key, customization"),
		FH_VAR("kupyna", kupyna, 256, "256, 512", "-"),
		FH_VAR("lsh256", lsh256, 256, "8-256 (step 8)", "-"),
		FH_VAR("lsh512", lsh512, 512, "8-512 (step 8)", "-"),
		FH_FIXED("md5", md5, 128, "-"),
		FH_VAR("parallelhash128", parallelhash128, 256, "arbitrary (step 8)", "block-size, customization"),
		FH_VAR("parallelhash256", parallelhash256, 512, "arbitrary (step 8)", "block-size, customization"),
		FH_FIXED("sha1", sha1, 160, "-"),
		FH_FIXED("sha224", sha224, 224, "-"),
		FH_FIXED("sha256", sha256, 256, "-"),
		FH_FIXED("sha384", sha384, 384, "-"),
		FH_VAR("sha512", sha512, 512, "8-512 (step 8)", "-"),
		FH_VAR("sha3", sha3, 256, "224, 256, 384, 512", "-"),
		FH_VAR("skein256", skein256, 256, "arbitrary (step 8)", "key, personalization, nonce"),
		FH_VAR("skein512", skein512, 512, "arbitrary (step 8)", "key, personalization, nonce"),
		FH_VAR("skein1024", skein1024, 1024, "arbitrary (step 8)", "key, personalization, nonce"),
		FH_FIXED("sm3", sm3, 256, "-"),
		FH_VAR("streebog", streebog, 512, "256, 512", "-"),
		FH_FIXED("whirlpool", whirlpool, 512, "-"),

		// Extendable output functions (22)
		FH_XOF("ascon_xof", ascon_xof, 256, "-"),
		FH_XOF("ascon_cxof", ascon_cxof, 256, "customization"),
		FH_XOF("blake3", blake3, 256, "key, context"),
		FH_XOF("blake2xb_xof", blake2xb_xof, 512, "key, salt, personalization"),
		FH_XOF("blake2xs_xof", blake2xs_xof, 256, "key, salt, personalization"),
		FH_XOF("esch256_xof", esch256_xof, 256, "-"),
		FH_XOF("esch384_xof", esch384_xof, 384, "-"),
		FH_XOF("k12", k12, 256, "customization"),
		FH_XOF("kt128", kt128, 256, "customization"),
		FH_XOF("kt256", kt256, 512, "customization"),
		FH_XOF("m14", m14, 512, "customization"),
		FH_XOF("shake128", shake128, 256, "-"),
		FH_XOF("shake256", shake256, 512, "-"),
		FH_XOF("cshake128", cshake128, 256, "function-name, customization"),
		FH_XOF("cshake256", cshake256, 512, "function-name, customization"),
		FH_XOF("kmac128_xof", kmac128_xof, 256, "key, customization"),
		FH_XOF("kmac256_xof", kmac256_xof, 512, "key, customization"),
		FH_XOF("parallelhash128_xof", parallelhash128_xof, 256, "block-size, customization"),
		FH_XOF("parallelhash256_xof", parallelhash256_xof, 512, "block-size, customization"),
		FH_XOF("skein256_xof", skein256_xof, 256, "key, personalization, nonce"),
		FH_XOF("skein512_xof", skein512_xof, 512, "key, personalization, nonce"),
		FH_XOF("skein1024_xof", skein1024_xof, 1024, "key, personalization, nonce"),
	};
	return entries;
}

#undef FH_FIXED
#undef FH_VAR
#undef FH_XOF

const registry_entry* find_entry(std::string_view normalized) noexcept
{
	for (const auto& entry : registry())
	{
		if (entry.info.name == normalized)
			return &entry;
	}
	return nullptr;
}

} // namespace

std::expected<std::string, std::string> decode_param_value(std::string_view raw)
{
	if (raw.size() >= 4 && to_lower_ascii(raw.substr(0, 4)) == "hex:")
	{
		std::string_view hex = raw.substr(4);
		if ((hex.size() % 2) != 0)
			return std::unexpected(std::format("hex parameter '{}' has odd number of hex digits", raw));
		std::string decoded;
		decoded.reserve(hex.size() / 2);
		auto hex_nibble = [](char ch) -> int {
			if (ch >= '0' && ch <= '9') return ch - '0';
			if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
			if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
			return -1;
		};
		for (size_t i = 0; i < hex.size(); i += 2)
		{
			int hi = hex_nibble(hex[i]);
			int lo = hex_nibble(hex[i + 1]);
			if (hi < 0 || lo < 0)
				return std::unexpected(std::format("invalid hex character in '{}'", raw));
			decoded.push_back(static_cast<char>((hi << 4) | lo));
		}
		return decoded;
	}
	return std::string(raw);
}

std::expected<std::unique_ptr<any_hasher>, std::string> create_hasher(
	std::string_view spec,
	std::optional<size_t> explicit_bits,
	const algorithm_params& params)
{
	if (spec.empty())
		return std::unexpected("algorithm name must not be empty");

	std::string_view base = spec;
	std::optional<size_t> inline_bits;

	// Check explicit "/bits" or ":bits" separator first (e.g. sha512/256, blake2b:256, shake256/512)
	if (size_t sep = spec.find_first_of("/:"); sep != std::string_view::npos)
	{
		base = spec.substr(0, sep);
		auto parsed = parse_bits(spec.substr(sep + 1));
		if (!parsed)
			return std::unexpected(std::format("invalid algorithm spec '{}': {}", spec, parsed.error()));
		inline_bits = *parsed;
	}

	std::string norm = normalize_name(base);
	const registry_entry* entry = find_entry(norm);

	// If not an exact match and no "/" or ":" was used, try splitting a trailing "-<bits>" or "_<bits>"
	// (e.g. "sha3-256", "blake2b-256", "sha512-256", "kupyna-512", "shake256-512").
	if (!entry && !inline_bits)
	{
		if (size_t pos = norm.rfind('_'); pos != std::string::npos && pos + 1 < norm.size())
		{
			std::string_view prefix = std::string_view(norm).substr(0, pos);
			std::string_view suffix = std::string_view(norm).substr(pos + 1);
			if (const registry_entry* candidate = find_entry(prefix))
			{
				auto parsed = parse_bits(suffix);
				if (!parsed)
					return std::unexpected(std::format("invalid algorithm spec '{}': {}", spec, parsed.error()));
				entry = candidate;
				inline_bits = *parsed;
			}
		}
	}

	if (!entry)
		return std::unexpected(std::format("unknown algorithm '{}' (use --list to see supported algorithms)", spec));

	if (inline_bits && explicit_bits && *inline_bits != *explicit_bits)
	{
		return std::unexpected(std::format(
			"conflicting output lengths: {} bits in '{}' vs {} bits from --length",
			*inline_bits, spec, *explicit_bits));
	}

	std::optional<size_t> final_bits = explicit_bits ? explicit_bits : inline_bits;
	return entry->factory(final_bits, params);
}

std::span<const algorithm_info> list_algorithms() noexcept
{
	static const auto infos = [] {
		const auto& reg = registry();
		std::array<algorithm_info, std::tuple_size_v<std::remove_cvref_t<decltype(reg)>>> arr{};
		for (size_t i = 0; i < reg.size(); ++i)
			arr[i] = reg[i].info;
		return arr;
	}();
	return infos;
}

} // namespace filehasher

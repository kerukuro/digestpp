/*
This code is part of the digestpp filehasher example and released into public domain.
*/

#ifndef DIGESTPP_FILEHASHER_ALGORITHMS_HPP
#define DIGESTPP_FILEHASHER_ALGORITHMS_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace filehasher
{

struct algorithm_params
{
	std::optional<std::string> key;
	std::optional<std::string> salt;
	std::optional<std::string> customization;
	std::optional<std::string> personalization;
	std::optional<std::string> nonce;
	std::optional<std::string> function_name;
	std::optional<uint64_t> block_size;
	std::optional<std::string> context;

	bool any_set() const noexcept
	{
		return key || salt || customization || personalization || nonce || function_name || block_size || context;
	}
};

struct algorithm_info
{
	std::string_view name;
	std::string_view kind;
	size_t default_bits;
	std::string_view supported_sizes;
	std::string_view optional_params;
};

struct any_hasher
{
	virtual ~any_hasher() = default;
	virtual void reset() = 0;
	virtual void absorb(std::span<const unsigned char> data) = 0;
	virtual std::string final_hex() = 0;
	virtual std::string tag_name() const = 0;
	virtual size_t output_bits() const noexcept = 0;
};

// Decode an optional parameter value (supports "hex:<hex-digits>" for raw binary values).
std::expected<std::string, std::string> decode_param_value(std::string_view raw);

// Create a type-erased hasher from an algorithm spec (e.g. "sha256", "sha3-256", "blake2b/256", "shake256/512").
std::expected<std::unique_ptr<any_hasher>, std::string> create_hasher(
	std::string_view spec,
	std::optional<size_t> explicit_bits,
	const algorithm_params& params);

// Return metadata for all supported digestpp algorithms.
std::span<const algorithm_info> list_algorithms() noexcept;

} // namespace filehasher

#endif // DIGESTPP_FILEHASHER_ALGORITHMS_HPP

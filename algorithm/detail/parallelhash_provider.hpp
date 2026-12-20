/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_PARALLELHASH_HPP
#define DIGESTPP_PROVIDERS_PARALLELHASH_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>
#ifdef _OPENMP
#include <vector>
#endif

#include "../../detail/functions.hpp"
#include "../../detail/validate_hash_size.hpp"
#include "shake_provider.hpp"

namespace digestpp
{

namespace detail
{

template<size_t C, bool XOF, size_t HS = 0, uint64_t BS = 0, bool StaticB = false>
class parallelhash_provider
{
public:
	static const bool is_xof = XOF;
	static const bool has_static_block_size = StaticB;
	static const uint64_t default_block_size = 8192ull;

	template<bool xof = XOF, size_t hss = HS, typename std::enable_if<!xof && hss == 0>::type* = nullptr>
	parallelhash_provider(size_t hashsize)
		: hs(hashsize), block_size(initial_block_size), block_pos(0), block_count(0), squeezing(false)
	{
		static_assert(C == 128 || C == 256, "ParallelHash only supports 128 and 256 bits");
		static_assert(!StaticB || BS > 0, "invalid block size");
		validate_hash_size(hashsize, SIZE_MAX);
	}

	template<bool xof = XOF, size_t hss = HS, typename std::enable_if<!xof && hss != 0>::type* = nullptr>
	parallelhash_provider()
		: hs(hss), block_size(initial_block_size), block_pos(0), block_count(0), squeezing(false)
	{
		static_assert(C == 128 || C == 256, "ParallelHash only supports 128 and 256 bits");
		static_assert(!StaticB || BS > 0, "invalid block size");
		static_assert(hss > 0 && hss % 8 == 0, "invalid hash size");
	}

	template<bool xof = XOF, typename std::enable_if<xof>::type* = nullptr>
	parallelhash_provider()
		: hs(0), block_size(initial_block_size), block_pos(0), block_count(0), squeezing(false)
	{
		static_assert(C == 128 || C == 256, "ParallelHash only supports 128 and 256 bits");
		static_assert(!StaticB || BS > 0, "invalid block size");
	}

	~parallelhash_provider()
	{
		clear();
	}

	inline void set_block_size(uint64_t bs)
	{
		if (!bs)
			throw std::runtime_error("invalid block size");
		block_size = bs;
	}

	inline void set_customization(const std::string& customization)
	{
		main.set_customization(customization);
	}

	inline void init()
	{
		squeezing = false;
		block_pos = 0;
		block_count = 0;
		main.set_function_name("ParallelHash");
		main.init();
		leaf.init();

		unsigned char buf[16];
		size_t len = shake_functions::left_encode(block_size, buf);
		main.update(buf, len);
		zero_memory(buf, sizeof(buf));
	}

	inline void update(const unsigned char* data, size_t len)
	{
		if (squeezing)
			throw std::runtime_error("cannot absorb after squeeze");
		if (!len)
			return;

		// Complete an open partial leaf block first.
		if (block_pos > 0)
		{
			const uint64_t need = block_size - block_pos;
			const size_t take = (static_cast<uint64_t>(len) < need) ? len : static_cast<size_t>(need);
			leaf.update(data, take);
			data += take;
			len -= take;
			block_pos += take;
			if (block_pos == block_size)
			{
				unsigned char cv[cv_bytes];
				leaf.squeeze(cv, cv_bytes);
				main.update(cv, cv_bytes);
				zero_memory(cv, sizeof(cv));
				leaf.init();
				block_pos = 0;
				++block_count;
			}
		}

		// Hash contiguous full B-byte blocks directly from caller memory (zero-copy + OpenMP).
		if (len > 0 && static_cast<uint64_t>(len) >= block_size)
		{
			const size_t blk_sz = static_cast<size_t>(block_size);
			const size_t full_blks = len / blk_sz;
			hash_full_blocks(data, full_blks, blk_sz);
			const size_t consumed = full_blks * blk_sz;
			data += consumed;
			len -= consumed;
			block_count += full_blks;
		}

		// Stream any trailing partial block (< B bytes) into the leaf sponge.
		if (len > 0)
		{
			leaf.update(data, len);
			block_pos = len;
		}
	}

	inline void squeeze(unsigned char* hash, size_t len)
	{
		if (!len)
			return;
		if (!squeezing)
		{
			if (block_pos > 0)
			{
				unsigned char cv[cv_bytes];
				leaf.squeeze(cv, cv_bytes);
				main.update(cv, cv_bytes);
				zero_memory(cv, sizeof(cv));
				block_pos = 0;
				++block_count;
			}
			unsigned char buf[16];
			size_t rlen = shake_functions::right_encode(block_count, buf, false);
			main.update(buf, rlen);
			rlen = shake_functions::right_encode(final_encoded_bits(), buf, false);
			main.update(buf, rlen);
			zero_memory(buf, sizeof(buf));
			squeezing = true;
		}
		main.squeeze(hash, len);
	}

	inline void final(unsigned char* hash)
	{
		squeeze(hash, hs / 8);
	}

	inline void clear()
	{
		main.clear();
		leaf.clear();
		block_size = initial_block_size;
		block_pos = 0;
		block_count = 0;
		squeezing = false;
	}

	inline size_t hash_size() const
	{
		return hs;
	}

private:
	static const size_t rate_bits = (C == 128) ? 1344 : 1088;
	static const size_t rate_bytes = rate_bits / 8;
	static const size_t cv_bytes = C / 4;
	static const uint64_t initial_block_size = StaticB ? BS : default_block_size;

	template<bool xof = XOF, typename std::enable_if<xof>::type* = nullptr>
	inline uint64_t final_encoded_bits() const
	{
		return 0ull;
	}

	template<bool xof = XOF, typename std::enable_if<!xof>::type* = nullptr>
	inline uint64_t final_encoded_bits() const
	{
		return static_cast<uint64_t>(hs);
	}

	// Zero-copy SHAKE128/256 leaf hash of a complete B-byte block directly from caller memory.
	static inline void hash_leaf_block(const unsigned char* blk, size_t blk_sz, unsigned char* cv_out)
	{
		uint64_t A[25] = {};
		const size_t full_rate_blks = blk_sz / rate_bytes;
		if (full_rate_blks)
		{
			sha3_functions::transform<24>(blk, full_rate_blks, A, rate_bits);
			blk += full_rate_blks * rate_bytes;
		}
		const size_t rem = blk_sz % rate_bytes;
		unsigned char pad[rate_bytes];
		if (rem)
			memcpy(pad, blk, rem);
		pad[rem] = 0x1F;
		if (rem + 1 < rate_bytes)
			memset(pad + rem + 1, 0, rate_bytes - rem - 1);
		pad[rate_bytes - 1] |= 0x80;
		sha3_functions::transform<24>(pad, 1, A, rate_bits);
		store_le_bytes(cv_out, A, 0, cv_bytes);
		zero_memory(A, sizeof(A));
		zero_memory(pad, sizeof(pad));
	}

	inline void hash_full_blocks(const unsigned char* data, size_t num_blks, size_t blk_sz)
	{
#ifdef _OPENMP
		const size_t min_parallel_bytes = 65536;
		const size_t max_batch_blks = 4096;
		if (num_blks >= 2 && (blk_sz >= min_parallel_bytes || num_blks >= (min_parallel_bytes + blk_sz - 1) / blk_sz))
		{
			const size_t batch_cap = std::min<size_t>(num_blks, max_batch_blks);
			std::vector<unsigned char> cvs(batch_cap * cv_bytes);
			scoped_zero guard(cvs.data(), cvs.size());
			size_t offset = 0;
			while (offset < num_blks)
			{
				const size_t batch = std::min<size_t>(num_blks - offset, batch_cap);
				const unsigned char* batch_data = data + offset * blk_sz;
#pragma omp parallel for schedule(static)
				for (int i = 0; i < static_cast<int>(batch); ++i)
				{
					hash_leaf_block(
						batch_data + static_cast<size_t>(i) * blk_sz,
						blk_sz,
						cvs.data() + static_cast<size_t>(i) * cv_bytes);
				}
				main.update(cvs.data(), batch * cv_bytes);
				offset += batch;
			}
			return;
		}
#endif
		unsigned char cv[cv_bytes];
		scoped_zero guard(cv, sizeof(cv));
		for (size_t i = 0; i < num_blks; ++i)
		{
			hash_leaf_block(data + i * blk_sz, blk_sz, cv);
			main.update(cv, cv_bytes);
		}
	}

	size_t hs;
	uint64_t block_size;
	uint64_t block_pos;
	uint64_t block_count;
	bool squeezing;
	shake_provider<C, 24> main;
	shake_provider<C, 24> leaf;
};

} // namespace detail

} // namespace digestpp

#endif // DIGESTPP_PROVIDERS_PARALLELHASH_HPP

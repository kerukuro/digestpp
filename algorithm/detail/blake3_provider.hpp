/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_BLAKE3_HPP
#define DIGESTPP_PROVIDERS_BLAKE3_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#ifdef _OPENMP
#include <vector>
#endif

#include "../../detail/functions.hpp"
#include "constants/blake3_constants.hpp"

namespace digestpp
{

namespace detail
{

namespace blake3_functions
{
	static DIGESTPP_ALWAYS_INLINE void store_le32(unsigned char* dst, uint32_t val)
	{
		uint32_t le = to_le(val);
		std::memcpy(dst, &le, sizeof(le));
	}

	static DIGESTPP_ALWAYS_INLINE void G(uint32_t& a, uint32_t& b, uint32_t& c, uint32_t& d, uint32_t mx, uint32_t my)
	{
		a = a + b + mx;
		d = rotate_right(d ^ a, 16);
		c = c + d;
		b = rotate_right(b ^ c, 12);
		a = a + b + my;
		d = rotate_right(d ^ a, 8);
		c = c + d;
		b = rotate_right(b ^ c, 7);
	}

	static DIGESTPP_ALWAYS_INLINE void round(uint32_t* v, const uint32_t* m,
		size_t s0, size_t s1, size_t s2, size_t s3,
		size_t s4, size_t s5, size_t s6, size_t s7,
		size_t s8, size_t s9, size_t s10, size_t s11,
		size_t s12, size_t s13, size_t s14, size_t s15)
	{
		G(v[0], v[4], v[8],  v[12], m[s0],  m[s1]);
		G(v[1], v[5], v[9],  v[13], m[s2],  m[s3]);
		G(v[2], v[6], v[10], v[14], m[s4],  m[s5]);
		G(v[3], v[7], v[11], v[15], m[s6],  m[s7]);
		G(v[0], v[5], v[10], v[15], m[s8],  m[s9]);
		G(v[1], v[6], v[11], v[12], m[s10], m[s11]);
		G(v[2], v[7], v[8],  v[13], m[s12], m[s13]);
		G(v[3], v[4], v[9],  v[14], m[s14], m[s15]);
	}

	static inline void permute_state(uint32_t v[16], const uint32_t cv[8], const uint32_t m[16],
		uint32_t block_len, uint64_t counter, uint32_t flags)
	{
		v[0]  = cv[0];
		v[1]  = cv[1];
		v[2]  = cv[2];
		v[3]  = cv[3];
		v[4]  = cv[4];
		v[5]  = cv[5];
		v[6]  = cv[6];
		v[7]  = cv[7];
		v[8]  = blake3_constants<void>::IV[0];
		v[9]  = blake3_constants<void>::IV[1];
		v[10] = blake3_constants<void>::IV[2];
		v[11] = blake3_constants<void>::IV[3];
		v[12] = static_cast<uint32_t>(counter);
		v[13] = static_cast<uint32_t>(counter >> 32);
		v[14] = block_len;
		v[15] = flags;

		// 7 unrolled rounds with precomputed BLAKE3 message schedule permutations
		round(v, m,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15);
		round(v, m,  2,  6,  3, 10,  7,  0,  4, 13,  1, 11, 12,  5,  9, 14, 15,  8);
		round(v, m,  3,  4, 10, 12, 13,  2,  7, 14,  6,  5,  9,  0, 11, 15,  8,  1);
		round(v, m, 10,  7, 12,  9, 14,  3, 13, 15,  4,  0, 11,  2,  5,  8,  1,  6);
		round(v, m, 12, 13,  9, 11, 15, 10, 14,  8,  7,  2,  5,  3,  0,  1,  6,  4);
		round(v, m,  9, 14, 11,  5,  8, 12, 15,  1, 13,  3,  0, 10,  2,  6,  4,  7);
		round(v, m, 11, 15,  5,  0,  1,  9,  8,  6, 14, 10,  2, 12,  3,  4,  7, 13);
	}

	static inline void compress_cv_words(const uint32_t cv[8], const uint32_t m[16],
		uint32_t block_len, uint64_t counter, uint32_t flags, uint32_t out_cv[8])
	{
		uint32_t v[16];
		permute_state(v, cv, m, block_len, counter, flags);
		for (size_t i = 0; i < 8; ++i)
			out_cv[i] = v[i] ^ v[i + 8];
		zero_memory(v, sizeof(v));
	}

	static inline void compress_cv_bytes(const uint32_t cv[8], const unsigned char* block,
		uint32_t block_len, uint64_t counter, uint32_t flags, uint32_t out_cv[8])
	{
		uint32_t m[16];
		for (size_t i = 0; i < 16; ++i)
			m[i] = load_le<uint32_t>(block + i * 4);
		compress_cv_words(cv, m, block_len, counter, flags, out_cv);
		zero_memory(m, sizeof(m));
	}

	static inline void compress_xof_words(const uint32_t cv[8], const uint32_t m[16],
		uint32_t block_len, uint64_t counter, uint32_t flags, unsigned char out[64])
	{
		uint32_t v[16];
		permute_state(v, cv, m, block_len, counter, flags);
		for (size_t i = 0; i < 8; ++i)
		{
			store_le32(out + i * 4, v[i] ^ v[i + 8]);
			store_le32(out + (i + 8) * 4, v[i + 8] ^ cv[i]);
		}
		zero_memory(v, sizeof(v));
	}

	static inline void compress_parent_cv(const uint32_t left_cv[8], const uint32_t right_cv[8],
		const uint32_t key_words[8], uint32_t flags, uint32_t out_cv[8])
	{
		uint32_t m[16];
		std::memcpy(m, left_cv, 32);
		std::memcpy(m + 8, right_cv, 32);
		compress_cv_words(key_words, m, 64, 0, flags | blake3_constants<void>::PARENT, out_cv);
		zero_memory(m, sizeof(m));
	}

	static inline void compress_chunk_full(const unsigned char* chunk_data, uint64_t chunk_counter,
		const uint32_t key_words[8], uint32_t flags, uint32_t out_cv[8])
	{
		uint32_t cv[8];
		std::memcpy(cv, key_words, 32);
		compress_cv_bytes(cv, chunk_data, 64, chunk_counter, flags | blake3_constants<void>::CHUNK_START, cv);
		for (size_t b = 1; b < 15; ++b)
			compress_cv_bytes(cv, chunk_data + b * 64, 64, chunk_counter, flags, cv);
		compress_cv_bytes(cv, chunk_data + 15 * 64, 64, chunk_counter, flags | blake3_constants<void>::CHUNK_END, out_cv);
		zero_memory(cv, sizeof(cv));
	}
} // namespace blake3_functions

class blake3_provider
{
public:
	static const bool is_xof = true;

	blake3_provider()
		: mode_flags(0), chunk_counter(0), buf_len(0), blocks_compressed(0),
		  cv_stack_len(0), root_block_len(0), root_counter(0), root_flags(0),
		  out_block_counter(0), out_pos(0), squeezing(false), out_buf_valid(false)
	{
		std::memcpy(key_words, blake3_constants<void>::IV, sizeof(key_words));
		zero_memory(chunk_cv, sizeof(chunk_cv));
		zero_memory(buf, sizeof(buf));
		zero_memory(cv_stack, sizeof(cv_stack));
		zero_memory(root_cv, sizeof(root_cv));
		zero_memory(root_block, sizeof(root_block));
		zero_memory(out_buf, sizeof(out_buf));
	}

	~blake3_provider()
	{
		clear();
	}

	inline void set_key(const unsigned char* key, size_t len)
	{
		if (mode_flags == blake3_constants<void>::DERIVE_KEY_MATERIAL)
			throw std::runtime_error("cannot set both key and context in BLAKE3");
		if (len != key_len || !key)
			throw std::runtime_error("BLAKE3 requires a 32-byte key");
		for (size_t i = 0; i < 8; ++i)
			key_words[i] = load_le<uint32_t>(key + i * 4);
		mode_flags = blake3_constants<void>::KEYED_HASH;
	}

	inline void set_context(const unsigned char* ctx, size_t len)
	{
		if (mode_flags == blake3_constants<void>::KEYED_HASH)
			throw std::runtime_error("cannot set both key and context in BLAKE3");
		if (len > 0 && !ctx)
			throw std::runtime_error("invalid context pointer");

		// Stage 1: derive 32-byte context key using IV + DERIVE_KEY_CONTEXT
		blake3_provider ctx_hasher;
		ctx_hasher.mode_flags = blake3_constants<void>::DERIVE_KEY_CONTEXT;
		ctx_hasher.init();
		if (len > 0)
			ctx_hasher.update(ctx, len);
		unsigned char ctx_key_bytes[32];
		scoped_zero guard(ctx_key_bytes, sizeof(ctx_key_bytes));
		ctx_hasher.squeeze(ctx_key_bytes, sizeof(ctx_key_bytes));

		for (size_t i = 0; i < 8; ++i)
			key_words[i] = load_le<uint32_t>(ctx_key_bytes + i * 4);
		mode_flags = blake3_constants<void>::DERIVE_KEY_MATERIAL;
	}

	inline void init()
	{
		std::memcpy(chunk_cv, key_words, sizeof(chunk_cv));
		chunk_counter = 0;
		buf_len = 0;
		blocks_compressed = 0;
		cv_stack_len = 0;
		root_block_len = 0;
		root_counter = 0;
		root_flags = 0;
		out_block_counter = 0;
		out_pos = 0;
		squeezing = false;
		out_buf_valid = false;
		zero_memory(buf, sizeof(buf));
		zero_memory(out_buf, sizeof(out_buf));
	}

	inline void update(const unsigned char* data, size_t len)
	{
		if (squeezing)
			throw std::runtime_error("cannot absorb after squeeze");
		if (!len)
			return;

		// 1. If there is an active partial or full chunk in chunk_state, handle it first.
		size_t cur_chunk_len = static_cast<size_t>(blocks_compressed) * block_len + buf_len;
		if (cur_chunk_len > 0)
		{
			if (cur_chunk_len < chunk_len)
			{
				size_t take = std::min(len, chunk_len - cur_chunk_len);
				update_chunk(data, take);
				data += take;
				len -= take;
				if (!len)
					return;
			}
			// chunk_state is now full (1024 bytes) and more input bytes remain -> push its CV.
			push_current_chunk();
		}

		// 2. chunk_state is empty and len > 0. Batch contiguous full 1024-byte chunks,
		//    always keeping at least 1 byte (up to 1024 bytes) for the active chunk_state.
		if (len > chunk_len)
		{
			size_t full_chunks = (len - 1) / chunk_len;
			if (static_cast<uint64_t>(full_chunks) > max_pushable_chunks - chunk_counter)
				throw std::runtime_error("BLAKE3 input length limit exceeded");
			process_full_chunks(data, full_chunks);
			data += full_chunks * chunk_len;
			len -= full_chunks * chunk_len;
		}

		// 3. Absorb the remaining 1..1024 bytes into the active chunk_state.
		update_chunk(data, len);
	}

	inline void seek(uint64_t byte_offset)
	{
		if (!squeezing)
			finalize_root();
		out_block_counter = byte_offset / block_len;
		out_pos = static_cast<size_t>(byte_offset % block_len);
		out_buf_valid = false;
	}

	inline void squeeze(unsigned char* hash, size_t len)
	{
		if (!squeezing)
		{
			finalize_root();
			out_block_counter = 0;
			out_pos = 0;
			out_buf_valid = false;
		}
		if (!len)
			return;

		if (out_pos > 0)
		{
			if (!out_buf_valid)
			{
				blake3_functions::compress_xof_words(root_cv, root_block, root_block_len,
					out_block_counter, root_flags | blake3_constants<void>::ROOT, out_buf);
				out_buf_valid = true;
			}
			size_t take = std::min(len, block_len - out_pos);
			std::memcpy(hash, out_buf + out_pos, take);
			hash += take;
			len -= take;
			out_pos += take;
			if (out_pos == block_len)
			{
				out_pos = 0;
				++out_block_counter;
				out_buf_valid = false;
			}
		}

		while (len >= block_len)
		{
			blake3_functions::compress_xof_words(root_cv, root_block, root_block_len,
				out_block_counter, root_flags | blake3_constants<void>::ROOT, hash);
			hash += block_len;
			len -= block_len;
			++out_block_counter;
		}

		if (len > 0)
		{
			blake3_functions::compress_xof_words(root_cv, root_block, root_block_len,
				out_block_counter, root_flags | blake3_constants<void>::ROOT, out_buf);
			out_buf_valid = true;
			std::memcpy(hash, out_buf, len);
			out_pos = len;
		}
	}

	inline void clear()
	{
		zero_memory(key_words, sizeof(key_words));
		zero_memory(chunk_cv, sizeof(chunk_cv));
		zero_memory(buf, sizeof(buf));
		zero_memory(cv_stack, sizeof(cv_stack));
		zero_memory(root_cv, sizeof(root_cv));
		zero_memory(root_block, sizeof(root_block));
		zero_memory(out_buf, sizeof(out_buf));

		std::memcpy(key_words, blake3_constants<void>::IV, sizeof(key_words));
		mode_flags = 0;
		chunk_counter = 0;
		buf_len = 0;
		blocks_compressed = 0;
		cv_stack_len = 0;
		root_block_len = 0;
		root_counter = 0;
		root_flags = 0;
		out_block_counter = 0;
		out_pos = 0;
		squeezing = false;
		out_buf_valid = false;
	}

	inline size_t hash_size() const
	{
		return 0;
	}

private:
	static const size_t block_len = 64;
	static const size_t chunk_len = 1024;
	static const size_t key_len = 32;
	static const size_t max_depth = 54;
	static const uint64_t max_pushable_chunks = (1ull << max_depth) - 1ull;

	inline uint32_t chunk_start_flag() const
	{
		return blocks_compressed == 0 ? blake3_constants<void>::CHUNK_START : 0u;
	}

	inline void update_chunk(const unsigned char* data, size_t len)
	{
		while (len > 0)
		{
			if (buf_len == block_len)
			{
				blake3_functions::compress_cv_bytes(chunk_cv, buf, static_cast<uint32_t>(block_len),
					chunk_counter, mode_flags | chunk_start_flag(), chunk_cv);
				++blocks_compressed;
				buf_len = 0;
			}

			// Fast zero-copy path for full blocks when buffer is empty and more bytes follow
			if (buf_len == 0 && len > block_len)
			{
				size_t full_blocks = (len - 1) / block_len;
				for (size_t b = 0; b < full_blocks; ++b)
				{
					blake3_functions::compress_cv_bytes(chunk_cv, data + b * block_len,
						static_cast<uint32_t>(block_len), chunk_counter,
						mode_flags | chunk_start_flag(), chunk_cv);
					++blocks_compressed;
				}
				data += full_blocks * block_len;
				len -= full_blocks * block_len;
			}

			size_t take = std::min(len, block_len - buf_len);
			std::memcpy(buf + buf_len, data, take);
			buf_len = static_cast<uint8_t>(buf_len + take);
			data += take;
			len -= take;
		}
	}

	inline void add_chunk_cv(uint32_t new_cv[8], uint64_t total_chunks)
	{
		while ((total_chunks & 1ull) == 0)
		{
			--cv_stack_len;
			blake3_functions::compress_parent_cv(cv_stack[cv_stack_len], new_cv, key_words, mode_flags, new_cv);
			total_chunks >>= 1;
		}
		std::memcpy(cv_stack[cv_stack_len], new_cv, 32);
		++cv_stack_len;
	}

	inline void push_current_chunk()
	{
		if (chunk_counter >= max_pushable_chunks)
			throw std::runtime_error("BLAKE3 input length limit exceeded");
		uint32_t cv[8];
		scoped_zero guard(cv, sizeof(cv));
		blake3_functions::compress_cv_bytes(chunk_cv, buf, static_cast<uint32_t>(buf_len),
			chunk_counter, mode_flags | chunk_start_flag() | blake3_constants<void>::CHUNK_END, cv);
		++chunk_counter;
		add_chunk_cv(cv, chunk_counter);

		std::memcpy(chunk_cv, key_words, sizeof(chunk_cv));
		buf_len = 0;
		blocks_compressed = 0;
		zero_memory(buf, sizeof(buf));
	}

	inline void process_full_chunks(const unsigned char* data, size_t num_chunks)
	{
#ifdef _OPENMP
		const size_t min_parallel_chunks = 64;
		const size_t max_batch_chunks = 4096;
		if (num_chunks >= min_parallel_chunks)
		{
			const size_t batch_cap = std::min<size_t>(num_chunks, max_batch_chunks);
			std::vector<uint32_t> cvs(batch_cap * 8);
			scoped_zero guard(cvs.data(), cvs.size() * sizeof(uint32_t));
			size_t offset = 0;
			while (offset < num_chunks)
			{
				const size_t batch = std::min<size_t>(num_chunks - offset, batch_cap);
				const unsigned char* batch_data = data + offset * chunk_len;
				const uint64_t base_counter = chunk_counter;
#pragma omp parallel for schedule(static)
				for (int i = 0; i < static_cast<int>(batch); ++i)
				{
					blake3_functions::compress_chunk_full(
						batch_data + static_cast<size_t>(i) * chunk_len,
						base_counter + static_cast<uint64_t>(i),
						key_words, mode_flags,
						cvs.data() + static_cast<size_t>(i) * 8);
				}
				for (size_t i = 0; i < batch; ++i)
				{
					uint32_t cv[8];
					std::memcpy(cv, cvs.data() + i * 8, 32);
					++chunk_counter;
					add_chunk_cv(cv, chunk_counter);
					zero_memory(cv, sizeof(cv));
				}
				offset += batch;
			}
			return;
		}
#endif
		uint32_t cv[8];
		scoped_zero guard(cv, sizeof(cv));
		for (size_t i = 0; i < num_chunks; ++i)
		{
			blake3_functions::compress_chunk_full(data + i * chunk_len, chunk_counter, key_words, mode_flags, cv);
			++chunk_counter;
			add_chunk_cv(cv, chunk_counter);
		}
	}

	inline void finalize_root()
	{
		// Build the current chunk's output node (zero-padded final block).
		unsigned char padded[block_len];
		scoped_zero pad_guard(padded, sizeof(padded));
		if (buf_len > 0)
			std::memcpy(padded, buf, buf_len);
		if (buf_len < block_len)
			std::memset(padded + buf_len, 0, block_len - buf_len);

		std::memcpy(root_cv, chunk_cv, sizeof(root_cv));
		for (size_t i = 0; i < 16; ++i)
			root_block[i] = load_le<uint32_t>(padded + i * 4);
		root_block_len = static_cast<uint32_t>(buf_len);
		root_counter = chunk_counter;
		root_flags = mode_flags | chunk_start_flag() | blake3_constants<void>::CHUNK_END;

		// Merge remaining subtrees from the CV stack down to the root node.
		size_t remaining = cv_stack_len;
		while (remaining > 0)
		{
			--remaining;
			uint32_t right_cv[8];
			blake3_functions::compress_cv_words(root_cv, root_block, root_block_len, root_counter, root_flags, right_cv);
			std::memcpy(root_cv, key_words, sizeof(root_cv));
			std::memcpy(root_block, cv_stack[remaining], 32);
			std::memcpy(root_block + 8, right_cv, 32);
			root_block_len = static_cast<uint32_t>(block_len);
			root_counter = 0;
			root_flags = mode_flags | blake3_constants<void>::PARENT;
			zero_memory(right_cv, sizeof(right_cv));
		}

		squeezing = true;
	}

	uint32_t key_words[8];
	uint32_t mode_flags;
	uint32_t chunk_cv[8];
	uint64_t chunk_counter;
	unsigned char buf[block_len];
	uint8_t buf_len;
	uint8_t blocks_compressed;
	uint32_t cv_stack[max_depth][8];
	uint8_t cv_stack_len;

	uint32_t root_cv[8];
	uint32_t root_block[16];
	uint32_t root_block_len;
	uint64_t root_counter;
	uint32_t root_flags;

	unsigned char out_buf[block_len];
	uint64_t out_block_counter;
	size_t out_pos;
	bool squeezing;
	bool out_buf_valid;
};

} // namespace detail

} // namespace digestpp

#endif // DIGESTPP_PROVIDERS_BLAKE3_HPP


#include <digestpp/digestpp.hpp>
#include <digestpp/detail/ct_primitives.hpp>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <locale>
#include <numeric>
#include <sstream>

bool compare(const std::string& name, const std::string& actual, const std::string& expected)
{
	if (actual != expected)
	{
		std::cerr << name << " error: expected " << expected << ", actual " << actual << std::endl;
		return false;
	}
	return true;
}

template<typename H, template<typename> class M, typename std::enable_if<!digestpp::detail::is_xof<H>::value>::type* = nullptr>
std::string get_digest(size_t, digestpp::hasher<H, M>& hasher)
{
	return hasher.hexdigest();
}

template<typename H, template<typename> class M, typename std::enable_if<digestpp::detail::is_xof<H>::value>::type* = nullptr>
std::string get_digest(size_t size, digestpp::hasher<H, M>& hasher)
{
	return hasher.hexsqueeze(size);
}

template<typename H, template<typename> class M, typename std::enable_if<!digestpp::detail::is_xof<H>::value>::type* = nullptr>
bool is_xof(const digestpp::hasher<H, M>&)
{
	return false;
}

template<typename H, template<typename> class M, typename std::enable_if<digestpp::detail::is_xof<H>::value>::type* = nullptr>
bool is_xof(const digestpp::hasher<H, M>&)
{
	return true;
}

template<typename H>
bool update_test(const std::string& name, const H& h)
{
	std::array<unsigned char, 256> m;
	std::iota(std::begin(m), std::end(m), static_cast<unsigned char>(0));

	for (size_t l1 = 1; l1 < m.size() - 1; l1++)
	{
		for (size_t l2 = 1; l2 < m.size() - l1; l2++)
		{
			H h1 = h;
			H h2 = h;
			h1.absorb(m.data(), l1);
			std::string dummy;
			if (!is_xof(h1)) // also check that intermediate hexdigest doesn't change the result
				dummy = get_digest(32, h1);
			h1.absorb(m.data() + l1, l2);
			h2.absorb(m.data(), l1 + l2);
			std::string s1 = get_digest(32, h1);
			std::string s2 = get_digest(32, h2);

			if (s1 != s2 || dummy == s1)
			{
				std::cerr << name << " error: update test failed (l1=" << l1 <<", l2=" << l2 << ')' << std::endl;
				std::cerr << "s1: " << s1 << std::endl;
				std::cerr << "s2: " << s2 << std::endl;
				return false;
			}
		}
	}
	return true;
}

template<typename XOF>
bool xof_test(const std::string& name, const std::string& ts)
{
	XOF xof1, xof2, xof3;
	xof1.absorb(ts);
	xof2.absorb(ts);
	xof3.absorb(ts);

	std::string s1 = xof1.hexsqueeze(1000);
	std::string s2;
	for (int i = 0; i != 1000; i++)
		s2 += xof2.hexsqueeze(1);

	if (s1 != s2)
	{
		std::cerr << name << " error: batch squeeze result is not equal to per-byte squeeze" << std::endl;
		std::cerr << "s1: " << s1 << std::endl;
		std::cerr << "s2: " << s2 << std::endl;
		return false;
	}

	// Verify zero-length squeeze before first squeeze, mid-block, and on block boundaries
	{
		XOF xof_zero(xof3);
		xof_zero.squeeze(static_cast<unsigned char*>(nullptr), 0);
		if (!xof_zero.hexsqueeze(0).empty())
		{
			std::cerr << name << " error: hexsqueeze(0) returned non-empty string" << std::endl;
			return false;
		}
		std::vector<unsigned char> empty_out;
		xof_zero.squeeze(0, std::back_inserter(empty_out));
		if (!empty_out.empty())
		{
			std::cerr << name << " error: squeeze(0, it) wrote bytes" << std::endl;
			return false;
		}
		const size_t chunks[] = { 1, 7, 8, 16, 32, 64, 128, 136, 168, 440 };
		std::string s_zero;
		for (size_t chunk : chunks)
		{
			s_zero += xof_zero.hexsqueeze(chunk);
			xof_zero.squeeze(static_cast<unsigned char*>(nullptr), 0);
			s_zero += xof_zero.hexsqueeze(0);
		}
		if (s1 != s_zero)
		{
			std::cerr << name << " error: zero-length squeeze corrupted XOF output" << std::endl;
			std::cerr << "s1:     " << s1 << std::endl;
			std::cerr << "s_zero: " << s_zero << std::endl;
			return false;
		}
		for (size_t boundary : { 8u, 16u, 32u, 64u, 128u, 136u, 168u })
		{
			XOF xof_b(xof3);
			std::string sb = xof_b.hexsqueeze(boundary);
			xof_b.squeeze(static_cast<unsigned char*>(nullptr), 0);
			sb += xof_b.hexsqueeze(32);
			if (sb != s1.substr(0, (boundary + 32) * 2))
			{
				std::cerr << name << " error: zero-length squeeze at boundary " << boundary << " corrupted XOF output" << std::endl;
				return false;
			}
		}
	}

	// Verify zero-length squeeze on empty and 1-byte inputs
	for (const std::string& input : { std::string(), std::string("a") })
	{
		XOF xof_ref, xof_z;
		xof_ref.absorb(input);
		xof_z.absorb(input);
		xof_z.squeeze(static_cast<unsigned char*>(nullptr), 0);
		std::string ref = xof_ref.hexsqueeze(128);
		std::string actual = xof_z.hexsqueeze(128);
		if (ref != actual)
		{
			std::cerr << name << " error: zero-length squeeze failed for input len " << input.size() << std::endl;
			std::cerr << "ref:    " << ref << std::endl;
			std::cerr << "actual: " << actual << std::endl;
			return false;
		}
	}

	// Verify absorb() after squeeze() throws on all XOFs, and reset() allows absorbing again (F-14)
	{
		XOF xof_after(xof3);
		xof_after.hexsqueeze(16);
		bool threw = false;
		try
		{
			xof_after.absorb("more");
		}
		catch (const std::runtime_error&)
		{
			threw = true;
		}
		if (!threw)
		{
			std::cerr << name << " error: absorb() after squeeze() did not throw" << std::endl;
			return false;
		}
		xof_after.reset();
		xof_after.absorb(ts);
		if (xof_after.hexsqueeze(32) != s1.substr(0, 64))
		{
			std::cerr << name << " error: absorb() after reset() produced wrong output" << std::endl;
			return false;
		}
	}

#ifdef VERY_SLOW_TEST
	for (size_t l1 = 1; l1 < 1000; l1++)
	{
		for (size_t l2 = 1; l2 < 1000 - l1; l2++)
		{
			XOF xof4(xof3);
			std::string s3 = xof4.hexsqueeze(l1);
			s3 += xof4.hexsqueeze(l2);

			std::string expected = s1.substr(0, (l1+l2)*2);
			if (expected != s3)
			{
				std::cerr << name << " error: squeeze test failed (l1=" << l1 <<", l2=" << l2 << ')' << std::endl;
				std::cerr << "s1: " << expected << std::endl;
				std::cerr << "s3: " << s3 << std::endl;
				return false;
			}
		}
	}
#endif

	return true;
}

template<typename XOF>
bool keyed_xof_zero_squeeze_test(const std::string& name)
{
	XOF ref, test;
	ref.set_key("secret-key-0123456789").absorb("x");
	test.set_key("secret-key-0123456789").absorb("x");
	test.squeeze(static_cast<unsigned char*>(nullptr), 0);
	return compare(name, test.hexsqueeze(128), ref.hexsqueeze(128));
}

template<typename H>
bool invalid_hash_size_test(const std::string& name, std::initializer_list<size_t> invalid_sizes)
{
	for (size_t hs : invalid_sizes)
	{
		bool threw = false;
		try
		{
			H h(hs);
			(void)h;
		}
		catch (const std::runtime_error&)
		{
			threw = true;
		}
		if (!threw)
		{
			std::cerr << name << " error: expected std::runtime_error for invalid hash size " << hs << std::endl;
			return false;
		}
	}
	return true;
}

template<typename H, typename IT>
class can_absorb_iter
{
	template<typename U, typename I>
	static auto test(int) -> decltype(std::declval<U&>().absorb(std::declval<I>(), std::declval<I>()), std::true_type());
	template<typename, typename>
	static std::false_type test(...);
public:
	static constexpr bool value = std::is_same<decltype(test<H, IT>(0)), std::true_type>::value;
};

template<typename H>
class can_set_block_size
{
	template<typename U>
	static auto test(int) -> decltype(std::declval<U&>().set_block_size(std::declval<uint64_t>()), std::true_type());
	template<typename>
	static std::false_type test(...);
public:
	static constexpr bool value = std::is_same<decltype(test<H>(0)), std::true_type>::value;
};

class failing_streambuf : public std::streambuf
{
public:
	failing_streambuf(size_t bytes_before_fail) : remaining(bytes_before_fail) {}
protected:
	int_type underflow() override
	{
		if (remaining == 0)
			throw std::ios_base::failure("simulated stream read error");
		size_t n = std::min(remaining, sizeof(buf));
		std::fill(buf, buf + n, 'A');
		remaining -= n;
		setg(buf, buf, buf + n);
		return traits_type::to_int_type(buf[0]);
	}
private:
	size_t remaining;
	char buf[1024];
};

int test_examples()
{
	int errors = 0;

	std::string res = digestpp::blake2b().absorb("The quick brown fox jumps over the lazy dog").hexdigest();
	errors += !compare("BLAKE2B", res, "a8add4bdddfd93e4877d2746e62817b116364a1fa7bc148d95090bc7333b3673f82401cf7aa2e4cb1ecd90296e3f14cb5413f8ed77be73045b13914cdcd6a918");

	std::string str = "The quick brown fox jumps over the lazy dog";
	res = digestpp::blake2b(256).absorb(str).hexdigest();
	errors += !compare("BLAKE2B", res, "01718cec35cd3d796dd00020e0bfecb473ad23457d063b75eff29c0ffa2e58a9");

	std::vector<unsigned char> v(100);
	std::iota(v.begin(), v.end(), static_cast<unsigned char>(0));
	res = digestpp::sha512().absorb(v.begin(), v.end()).hexdigest();
	errors += !compare("SHA512", res, "af216a7122d29d6a7dc7b89c8b41c111e7c9a00781d4a867a1d75110b48a5a9c92a15d1dc2aeabb53b83bcffc50f44cfdcae29dc9984c8c84febd0189322be25");

	unsigned char c[32];
	std::iota(c, c + sizeof(c), static_cast<unsigned char>(0));
	res = digestpp::sha512(256).absorb(c, sizeof(c)).hexdigest();
	errors += !compare("SHA512/256", res, "b1915eae84b12616ce51d7e259b7aec3798d427a735bb13226d07119f651e981");

	std::string empty;
	std::istringstream istream(empty);
	res = digestpp::sha256().absorb(istream).hexdigest();
	errors += !compare("SHA256", res, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");

	res = digestpp::sha3(224).absorb("The quick brown fox ").absorb("jumps over the lazy dog").hexdigest();
	errors += !compare("SHA3/224", res, "d15dadceaa4d5d7bb3b48f446421d542e08ad8887305e28d58335795");

	digestpp::cshake256 xof;
	xof.set_customization("Customization");
	res = xof.absorb("The quick brown fox jumps over the lazy dog").hexsqueeze(64);
	errors += !compare("CSHAKE256", res, "202501c95942b134284eb379fc95841dc2439da8ed7f5206fc8a9ce87b77d0cc6a0ee7431a69eb1295f4f5e292ad63b6f0163d624f9586dc43c0a2fe7b4136f5");

	std::cout << "Example-test completed with " << errors << " errors." << std::endl;
	return errors;
}

int basic_self_test()
{
	int errors = 0;

	errors += !update_test("BLAKE/256", digestpp::blake(256));
	errors += !update_test("BLAKE/512", digestpp::blake(512));
	errors += !update_test("BLAKE2B/256", digestpp::blake2b(256));
	errors += !update_test("BLAKE2B/512", digestpp::blake2b(512));
	errors += !update_test("BLAKE2S/256", digestpp::blake2s(256));
	errors += !update_test("BLAKE2XB/256", digestpp::blake2xb(256));
	errors += !update_test("BLAKE2XB/512", digestpp::blake2xb(512));
	errors += !update_test("BLAKE2XS/256", digestpp::blake2xs(256));
	errors += !update_test("BLAKE2BP/512", digestpp::blake2bp(512));
	errors += !update_test("BLAKE2SP/256", digestpp::blake2sp(256));
	errors += !update_test("ECHO/256", digestpp::echo(256));
	errors += !update_test("ECHO/512", digestpp::echo(512));
	errors += !update_test("Esch/256", digestpp::esch(256));
	errors += !update_test("Esch/384", digestpp::esch(384));
	errors += !update_test("Groestl/256", digestpp::groestl(256));
	errors += !update_test("Groestl/512", digestpp::groestl(512));
	errors += !update_test("JH/256", digestpp::jh(256));
	errors += !update_test("JH/512", digestpp::jh(512));
	errors += !update_test("LSH256/256", digestpp::lsh256(256));
	errors += !update_test("LSH512/256", digestpp::lsh512(256));
	errors += !update_test("LSH512/512", digestpp::lsh512(512));
	errors += !update_test("SHA512/256", digestpp::sha512(256));
	errors += !update_test("SHA512/512", digestpp::sha512(512));
	errors += !update_test("SHA256", digestpp::sha256());
	errors += !update_test("SHA384", digestpp::sha384());
	errors += !update_test("SHA-3/256", digestpp::sha3(256));
	errors += !update_test("SHA-3/512", digestpp::sha3(512));
	errors += !update_test("SM3", digestpp::sm3());
	errors += !update_test("Whirlpool", digestpp::whirlpool());
	errors += !update_test("Kupyna/256", digestpp::kupyna(256));
	errors += !update_test("Kupyna/512", digestpp::kupyna(512));
	errors += !update_test("Streebog/256", digestpp::streebog(256));
	errors += !update_test("Streebog/512", digestpp::streebog(512));
	errors += !update_test("Skein256/256", digestpp::skein256(256));
	errors += !update_test("Skein512/256", digestpp::skein512(256));
	errors += !update_test("Skein512/512", digestpp::skein512(512));
	errors += !update_test("Skein1024/256", digestpp::skein1024(256));
	errors += !update_test("Skein1024/512", digestpp::skein1024(512));
	errors += !update_test("Skein1024/1024", digestpp::skein1024(1024));
	errors += !update_test("KMAC128/256", digestpp::kmac128(256));
	errors += !update_test("KMAC256/512", digestpp::kmac256(512));
	errors += !update_test("ParallelHash128/256", digestpp::parallelhash128(256));
	errors += !update_test("ParallelHash128/256 B=8", digestpp::parallelhash128(256).set_block_size(8));
	errors += !update_test("ParallelHash256/512", digestpp::parallelhash256(512));
	errors += !update_test("ParallelHash256/512 B=8", digestpp::parallelhash256(512).set_block_size(8));
	errors += !update_test("SHAKE128", digestpp::shake128());
	errors += !update_test("SHAKE256", digestpp::shake256());
	errors += !update_test("cSHAKE128", digestpp::cshake128());
	errors += !update_test("cSHAKE256", digestpp::cshake256());
	errors += !update_test("K12", digestpp::k12());
	errors += !update_test("M14", digestpp::m14());
	errors += !update_test("KMAC128-XOF", digestpp::kmac128_xof());
	errors += !update_test("KMAC256-XOF", digestpp::kmac256_xof());
	errors += !update_test("ParallelHash128-XOF", digestpp::parallelhash128_xof());
	errors += !update_test("ParallelHash256-XOF", digestpp::parallelhash256_xof());
	errors += !update_test("BLAKE3", digestpp::blake3());
	errors += !update_test("BLAKE2XB-XOF", digestpp::blake2xb_xof());
	errors += !update_test("BLAKE2XS-XOF", digestpp::blake2xs_xof());
	errors += !update_test("Skein256-XOF", digestpp::skein256_xof());
	errors += !update_test("Skein512-XOF", digestpp::skein512_xof());
	errors += !update_test("Skein1024-XOF", digestpp::skein1024_xof());
	errors += !update_test("ESCH256_XOF", digestpp::esch256_xof());
	errors += !update_test("ESCH384_XOF", digestpp::esch384_xof());

	std::string ts = "The quick brown fox jumps over the lazy dog";

	errors += !xof_test<digestpp::ascon_xof>("ASCON-XOF", ts);
	errors += !xof_test<digestpp::ascon_cxof>("ASCON-CXOF", ts);
	errors += !xof_test<digestpp::shake128>("SHAKE128", ts);
	errors += !xof_test<digestpp::shake256>("SHAKE256", ts);
	errors += !xof_test<digestpp::cshake128>("cSHAKE128", ts);
	errors += !xof_test<digestpp::cshake256>("cSHAKE256", ts);
	errors += !xof_test<digestpp::k12>("K12", ts);
	errors += !xof_test<digestpp::m14>("M14", ts);
	errors += !xof_test<digestpp::kmac128_xof>("KMAC128-XOF", ts);
	errors += !xof_test<digestpp::kmac256_xof>("KMAC256-XOF", ts);
	errors += !xof_test<digestpp::parallelhash128_xof>("ParallelHash128-XOF", ts);
	errors += !xof_test<digestpp::parallelhash256_xof>("ParallelHash256-XOF", ts);
	errors += !xof_test<digestpp::blake2xb_xof>("BLAKE2XB-XOF", ts);
	errors += !xof_test<digestpp::blake2xs_xof>("BLAKE2XS-XOF", ts);
	errors += !xof_test<digestpp::blake3>("BLAKE3", ts);
	errors += !xof_test<digestpp::skein256_xof>("Skein256-XOF", ts);
	errors += !xof_test<digestpp::skein512_xof>("Skein512-XOF", ts);
	errors += !xof_test<digestpp::skein1024_xof>("Skein1024-XOF", ts);
	errors += !xof_test<digestpp::esch256_xof>("ESCH256_XOF", ts);
	errors += !xof_test<digestpp::esch384_xof>("ESCH384_XOF", ts);

	// Verify keyed XOFs do not leak state or corrupt output on zero-length squeeze
	errors += !keyed_xof_zero_squeeze_test<digestpp::blake2xb_xof>("BLAKE2XB-XOF keyed zero-squeeze");
	errors += !keyed_xof_zero_squeeze_test<digestpp::blake2xs_xof>("BLAKE2XS-XOF keyed zero-squeeze");
	errors += !keyed_xof_zero_squeeze_test<digestpp::skein256_xof>("Skein256-XOF keyed zero-squeeze");
	errors += !keyed_xof_zero_squeeze_test<digestpp::skein512_xof>("Skein512-XOF keyed zero-squeeze");
	errors += !keyed_xof_zero_squeeze_test<digestpp::skein1024_xof>("Skein1024-XOF keyed zero-squeeze");
	errors += !keyed_xof_zero_squeeze_test<digestpp::kmac128_xof>("KMAC128-XOF keyed zero-squeeze");
	errors += !keyed_xof_zero_squeeze_test<digestpp::kmac256_xof>("KMAC256-XOF keyed zero-squeeze");

	// Verify invalid hash sizes throw std::runtime_error
	errors += !invalid_hash_size_test<digestpp::sha3>("SHA-3", { 0, 128, 255, 800, 1024 });
	errors += !invalid_hash_size_test<digestpp::blake>("BLAKE", { 0, 128, 513, 1024 });
	errors += !invalid_hash_size_test<digestpp::esch>("Esch", { 0, 128, 512, 1024, 4096 });
	errors += !invalid_hash_size_test<digestpp::kupyna>("Kupyna", { 0, 128, 384, 1024, 2048 });
	errors += !invalid_hash_size_test<digestpp::streebog>("Streebog", { 0, 64, 128, 384, 1024 });
	errors += !invalid_hash_size_test<digestpp::parallelhash128>("ParallelHash128", { 0, 7, 13, 255 });
	errors += !invalid_hash_size_test<digestpp::parallelhash256>("ParallelHash256", { 0, 7, 13, 255 });

	errors += !compare("BLAKE/256", digestpp::blake(256).absorb(ts).hexdigest(),
		"7576698ee9cad30173080678e5965916adbb11cb5245d386bf1ffda1cb26c9d7");

	errors += !compare("BLAKE/256", digestpp::static_size::blake<256>().absorb(ts).hexdigest(),
		"7576698ee9cad30173080678e5965916adbb11cb5245d386bf1ffda1cb26c9d7");

	errors += !compare("BLAKE2S/256", digestpp::blake2s(256).absorb(ts).hexdigest(),
		"606beeec743ccbeff6cbcdf5d5302aa855c256c29b88c8ed331ea1a6bf3c8812");

	errors += !compare("BLAKE2B/256", digestpp::blake2b(256).absorb(ts).hexdigest(),
		"01718cec35cd3d796dd00020e0bfecb473ad23457d063b75eff29c0ffa2e58a9");

	errors += !compare("BLAKE2S/256", digestpp::static_size::blake2s<256>().absorb(ts).hexdigest(),
		"606beeec743ccbeff6cbcdf5d5302aa855c256c29b88c8ed331ea1a6bf3c8812");

	errors += !compare("BLAKE2B/256", digestpp::static_size::blake2b<256>().absorb(ts).hexdigest(),
		"01718cec35cd3d796dd00020e0bfecb473ad23457d063b75eff29c0ffa2e58a9");

	errors += !compare("ECHO/256", digestpp::static_size::echo<256>().absorb(ts).hexdigest(),
		"3c3c10b84e818cbddfd71e1aefc6cb9cd7fd1b84acb5765813e716734a97d422");

	errors += !compare("Esch/256", digestpp::static_size::esch<256>().absorb(ts).hexdigest(),
		"d43f87a0fe60fc5925064880c6116c136b6d94fa24a93dffcb35d178c3af932c");

	errors += !compare("Groestl/256", digestpp::static_size::groestl<256>().absorb(ts).hexdigest(),
		"8c7ad62eb26a21297bc39c2d7293b4bd4d3399fa8afab29e970471739e28b301");

	errors += !compare("Groestl/256", digestpp::groestl(256).absorb(ts).hexdigest(),
		"8c7ad62eb26a21297bc39c2d7293b4bd4d3399fa8afab29e970471739e28b301");

	errors += !compare("JH/256", digestpp::jh(256).absorb(ts).hexdigest(),
		"6a049fed5fc6874acfdc4a08b568a4f8cbac27de933496f031015b38961608a0");

	errors += !compare("JH/256", digestpp::static_size::jh<256>().absorb(ts).hexdigest(),
		"6a049fed5fc6874acfdc4a08b568a4f8cbac27de933496f031015b38961608a0");

	errors += !compare("Kupyna/256", digestpp::kupyna(256).absorb(ts).hexdigest(),
		"996899f2d7422ceaf552475036b2dc120607eff538abf2b8dff471a98a4740c6");

	errors += !compare("Kupyna/256", digestpp::static_size::kupyna<256>().absorb(ts).hexdigest(),
		"996899f2d7422ceaf552475036b2dc120607eff538abf2b8dff471a98a4740c6");

	errors += !compare("SHA-256", digestpp::sha256().absorb(ts).hexdigest(),
		"d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592");

	errors += !compare("SHA-512/256", digestpp::sha512(256).absorb(ts).hexdigest(),
		"dd9d67b371519c339ed8dbd25af90e976a1eeefd4ad3d889005e532fc5bef04d");

	errors += !compare("SHA-512/256", digestpp::static_size::sha512<256>().absorb(ts).hexdigest(),
		"dd9d67b371519c339ed8dbd25af90e976a1eeefd4ad3d889005e532fc5bef04d");

	errors += !compare("SHA-3/256", digestpp::sha3(256).absorb(ts).hexdigest(),
		"69070dda01975c8c120c3aada1b282394e7f032fa9cf32f4cb2259a0897dfc04");

	errors += !compare("SHA-3/256", digestpp::static_size::sha3<256>().absorb(ts).hexdigest(),
		"69070dda01975c8c120c3aada1b282394e7f032fa9cf32f4cb2259a0897dfc04");

	errors += !compare("SHAKE128/256", digestpp::shake128().absorb(ts).hexsqueeze(32),
		"f4202e3c5852f9182a0430fd8144f0a74b95e7417ecae17db0f8cfeed0e3e66e");

	errors += !compare("Streebog/256", digestpp::streebog(256).absorb(ts).hexdigest(),
		"3e7dea7f2384b6c5a3d0e24aaa29c05e89ddd762145030ec22c71a6db8b2c1f4");

	errors += !compare("Streebog/256", digestpp::static_size::streebog<256>().absorb(ts).hexdigest(),
		"3e7dea7f2384b6c5a3d0e24aaa29c05e89ddd762145030ec22c71a6db8b2c1f4");

	errors += !compare("SM3", digestpp::sm3().absorb(ts).hexdigest(),
		"5fdfe814b8573ca021983970fc79b2218c9570369b4859684e2e4c3fc76cb8ea");

	errors += !compare("BLAKE2B/512", digestpp::blake2b(512).absorb(ts).hexdigest(),
		"a8add4bdddfd93e4877d2746e62817b116364a1fa7bc148d95090bc7333b3673"
		"f82401cf7aa2e4cb1ecd90296e3f14cb5413f8ed77be73045b13914cdcd6a918");

	errors += !compare("BLAKE2B/512", digestpp::static_size::blake2b<512>().absorb(ts).hexdigest(),
		"a8add4bdddfd93e4877d2746e62817b116364a1fa7bc148d95090bc7333b3673"
		"f82401cf7aa2e4cb1ecd90296e3f14cb5413f8ed77be73045b13914cdcd6a918");

	errors += !compare("Groestl/512", digestpp::groestl(512).absorb(ts).hexdigest(),
		"badc1f70ccd69e0cf3760c3f93884289da84ec13c70b3d12a53a7a8a4a513f99"
		"715d46288f55e1dbf926e6d084a0538e4eebfc91cf2b21452921ccde9131718d");

	errors += !compare("JH/512", digestpp::jh(512).absorb(ts).hexdigest(),
		"043f14e7c0775e7b1ef5ad657b1e858250b21e2e61fd699783f8634cb86f3ff9"
		"38451cabd0c8cdae91d4f659d3f9f6f654f1bfedca117ffba735c15fedda47a3");

	errors += !compare("JH/512", digestpp::static_size::jh<512>().absorb(ts).hexdigest(),
		"043f14e7c0775e7b1ef5ad657b1e858250b21e2e61fd699783f8634cb86f3ff9"
		"38451cabd0c8cdae91d4f659d3f9f6f654f1bfedca117ffba735c15fedda47a3");

	errors += !compare("Kupyna/512", digestpp::kupyna(512).absorb(ts).hexdigest(),
		"d1b469f43e0963735b6cd08a6e75fc370956d8afa9653b5231614decb1cceb81"
		"62ae5b8ff2dc3b02417f86dc4df621d0ca5b1ff399d494766c93a6d2513cae3a");

	errors += !compare("Kupyna/512", digestpp::static_size::kupyna<512>().absorb(ts).hexdigest(),
		"d1b469f43e0963735b6cd08a6e75fc370956d8afa9653b5231614decb1cceb81"
		"62ae5b8ff2dc3b02417f86dc4df621d0ca5b1ff399d494766c93a6d2513cae3a");

	errors += !compare("SHA-512", digestpp::sha512().absorb(ts).hexdigest(),
		"07e547d9586f6a73f73fbac0435ed76951218fb7d0c8d788a309d785436bbb64"
		"2e93a252a954f23912547d1e8a3b5ed6e1bfd7097821233fa0538f3db854fee6");

	errors += !compare("SHA3/512", digestpp::sha3(512).absorb(ts).hexdigest(),
		"01dedd5de4ef14642445ba5f5b97c15e47b9ad931326e4b0727cd94cefc44fff"
		"23f07bf543139939b49128caf436dc1bdee54fcb24023a08d9403f9b4bf0d450");

	errors += !compare("SHA3/512", digestpp::static_size::sha3<512>().absorb(ts).hexdigest(),
		"01dedd5de4ef14642445ba5f5b97c15e47b9ad931326e4b0727cd94cefc44fff"
		"23f07bf543139939b49128caf436dc1bdee54fcb24023a08d9403f9b4bf0d450");

	errors += !compare("SHAKE256/512", digestpp::shake256().absorb(ts).hexsqueeze(64),
		"2f671343d9b2e1604dc9dcf0753e5fe15c7c64a0d283cbbf722d411a0e36f6ca"
		"1d01d1369a23539cd80f7c054b6e5daf9c962cad5b8ed5bd11998b40d5734442");

	errors += !compare("Skein256/512", digestpp::skein256(512).absorb(ts).hexdigest(),
		"f8138e72cdd9e11cf09e4be198c234acb0d21a9f75f936e989cf532f1fa9f4fb"
		"21d255811f0f1592fb3617d04704add875ae7bd16ddbbeaed4eca6eb9675d2c6");

	errors += !compare("Skein256/512", digestpp::static_size::skein256<512>().absorb(ts).hexdigest(),
		"f8138e72cdd9e11cf09e4be198c234acb0d21a9f75f936e989cf532f1fa9f4fb"
		"21d255811f0f1592fb3617d04704add875ae7bd16ddbbeaed4eca6eb9675d2c6");

	errors += !compare("Skein256-XOF/512", digestpp::skein256_xof().absorb(ts).hexsqueeze(64),
		"217021fbabe331c5753024fe4c17a005a698b037859ca8f4f0fb9112dce5605c"
		"7c9c11b7bdaaeaf7e778488042772ac34c51a7c44c9d3471bb515a506312ded9");

	errors += !compare("Skein512/512", digestpp::skein512(512).absorb(ts).hexdigest(),
		"94c2ae036dba8783d0b3f7d6cc111ff810702f5c77707999be7e1c9486ff238a"
		"7044de734293147359b4ac7e1d09cd247c351d69826b78dcddd951f0ef912713");

	errors += !compare("Skein512/512", digestpp::static_size::skein512<512>().absorb(ts).hexdigest(),
		"94c2ae036dba8783d0b3f7d6cc111ff810702f5c77707999be7e1c9486ff238a"
		"7044de734293147359b4ac7e1d09cd247c351d69826b78dcddd951f0ef912713");

	errors += !compare("Skein512/512-personalized", digestpp::skein512(256).set_personalization("Skein").absorb(ts).hexdigest(),
		"89440a0472257aa5a90afe6e9599525dd9d5d2178b287b859b3814fff735f284");

	errors += !compare("Skein512/512-personalized", digestpp::static_size::skein512<256>().set_personalization("Skein").absorb(ts).hexdigest(),
		"89440a0472257aa5a90afe6e9599525dd9d5d2178b287b859b3814fff735f284");

	errors += !compare("Skein512/512-nonce",
			digestpp::skein512(256).set_personalization("Skein").set_nonce("ABCD").absorb(ts).hexdigest(),
		"d08265088e1c46f6c0a7c295747b21e5c4a7750bee699918db5ac999002a28e4");

	errors += !compare("Skein512/512-nonce",
			digestpp::static_size::skein512<256>().set_personalization("Skein").set_nonce("ABCD").absorb(ts).hexdigest(),
		"d08265088e1c46f6c0a7c295747b21e5c4a7750bee699918db5ac999002a28e4");

	errors += !compare("Skein512/512-params",
			digestpp::skein512(256).set_personalization("Skein").set_nonce("ABCD").set_key("Key").absorb(ts).hexdigest(),
		"e509a1c002625e84e0edae9c213732b4c57604f06ed78c99248cef05707ecaa5");

	errors += !compare("Skein512/512-params",
			digestpp::static_size::skein512<256>().set_personalization("Skein").set_nonce("ABCD").set_key("Key").absorb(ts).hexdigest(),
		"e509a1c002625e84e0edae9c213732b4c57604f06ed78c99248cef05707ecaa5");

	errors += !compare("Skein1024/512", digestpp::skein1024(512).absorb(ts).hexdigest(),
		"a40ba71fa36a8c1d152bfc68b79782ef206d2e74b9a072b11aa874e6ec2148d9"
		"37e9acd4ca1026ad636fed1a88b740112d782e2ca0e6c3bbe0dd2704a60a10a5");

	errors += !compare("Skein1024/512", digestpp::static_size::skein1024<512>().absorb(ts).hexdigest(),
		"a40ba71fa36a8c1d152bfc68b79782ef206d2e74b9a072b11aa874e6ec2148d9"
		"37e9acd4ca1026ad636fed1a88b740112d782e2ca0e6c3bbe0dd2704a60a10a5");

	errors += !compare("Streebog/512", digestpp::streebog(512).absorb(ts).hexdigest(),
		"d2b793a0bb6cb5904828b5b6dcfb443bb8f33efc06ad09368878ae4cdc8245b9"
		"7e60802469bed1e7c21a64ff0b179a6a1e0bb74d92965450a0adab69162c00fe");

	errors += !compare("Streebog/512", digestpp::static_size::streebog<512>().absorb(ts).hexdigest(),
		"d2b793a0bb6cb5904828b5b6dcfb443bb8f33efc06ad09368878ae4cdc8245b9"
		"7e60802469bed1e7c21a64ff0b179a6a1e0bb74d92965450a0adab69162c00fe");

	errors += !compare("Whirlpool", digestpp::whirlpool().absorb(ts).hexdigest(),
		"b97de512e91e3828b40d2b0fdce9ceb3c4a71f9bea8d88e75c4fa854df36725f"
		"d2b52eb6544edcacd6f8beddfea403cb55ae31f03ad62a5ef54e42ee82c3fb35");

	errors += !compare("K12/512", digestpp::k12().absorb(ts).hexsqueeze(64),
		"b4f249b4f77c58df170aa4d1723db1127d82f1d98d25ddda561ada459cd11a48"
		"9242e112dbfb1f99a1de1d7e830d457778a66d1dc2aa44d61a1da91655122fb7");

	errors += !compare("M14/512", digestpp::m14().absorb(ts).hexsqueeze(64),
		"3611bcaa666347770dbffd4562f137c5adfe2e09f3c4268ef7c7d7c0e6c5d59c"
		"21fa67c4cfdba29e449c944b1a16c4583f2be8a75fb4f7649df6b98698708ecf");

	errors += !compare("BLAKE2XS/512", digestpp::blake2xs(512).absorb(ts).hexdigest(),
		"e709f8377d21507c166e5dd2279a1f58b290792d65dafcc5647b6e439a974227"
		"503c341341572725709b874e95f13a438677aa6f9648467fd341e0f3e5421840");

	errors += !compare("BLAKE2XS/512", digestpp::static_size::blake2xs<512>().absorb(ts).hexdigest(),
		"e709f8377d21507c166e5dd2279a1f58b290792d65dafcc5647b6e439a974227"
		"503c341341572725709b874e95f13a438677aa6f9648467fd341e0f3e5421840");

	errors += !compare("BLAKE2XS-XOF/512", digestpp::blake2xs_xof().absorb(ts).hexsqueeze(64),
		"0650cde4df888a06eada0f0fecb3c17594304b4a03fdd678182f27db1238b174"
		"7e33c34ae539fe2179a7594442b5cc9a7a0f398bb15ac3095a397de6a60061d6");

	errors += !compare("BLAKE2XB/512", digestpp::blake2xb().absorb(ts).hexdigest(),
		"6136549d6849d7386e42a1b7c034a1ddd6527e055a8425db4f3ae3c044aa306d"
		"59c0bc428787d1539c5d13c703bfef01004e22277a84f5b0b093bed8268536b7");

	errors += !compare("BLAKE2XB/512", digestpp::static_size::blake2xb<512>().absorb(ts).hexdigest(),
		"6136549d6849d7386e42a1b7c034a1ddd6527e055a8425db4f3ae3c044aa306d"
		"59c0bc428787d1539c5d13c703bfef01004e22277a84f5b0b093bed8268536b7");

	errors += !compare("BLAKE2XB-XOF/512", digestpp::blake2xb_xof().absorb(ts).hexsqueeze(64),
		"364e84ca4c103df292306c93ebba6f6633d5e9cc8a95e040498e9a012d5ca534"
		"c5532e20be9705e9266ad829952104c694954be42a6f50d847f8a782910ffe4b");

	errors += !compare("BLAKE2B-key", digestpp::blake2b(136)
			.set_key("\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f\x10", 17)
			.set_salt("\x35\x62\x36\x62\x34\x31\x65\x64\x39\x62\x33\x34\x33\x66\x65\x30", 16)
			.set_personalization("\x35\x31\x32\x36\x66\x62\x32\x61\x33\x37\x34\x30\x30\x64\x32\x61", 16)
			.absorb("\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f", 16).hexdigest(),
		"e262ba3e2ab76efdf83513108e3b987d1b");

	errors += !compare("BLAKE2B-key", digestpp::static_size::blake2b<136>()
			.set_key("\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f\x10", 17)
			.set_salt("\x35\x62\x36\x62\x34\x31\x65\x64\x39\x62\x33\x34\x33\x66\x65\x30", 16)
			.set_personalization("\x35\x31\x32\x36\x66\x62\x32\x61\x33\x37\x34\x30\x30\x64\x32\x61", 16)
			.absorb("\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f", 16).hexdigest(),
		"e262ba3e2ab76efdf83513108e3b987d1b");

	errors += !compare("KMAC128", digestpp::kmac128(256)
		.set_key("\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4A\x4B\x4C\x4D\x4E\x4F"
			     "\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5A\x5B\x5C\x5D\x5E\x5F", 32)
		.absorb("\x00\x01\x02\x03", 4).hexdigest(),
		"e5780b0d3ea6f7d3a429c5706aa43a00fadbd7d49628839e3187243f456ee14e");

	errors += !compare("KMAC256", digestpp::kmac256(512)
		.set_customization("My Tagged Application")
		.set_key("\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4A\x4B\x4C\x4D\x4E\x4F"
			     "\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5A\x5B\x5C\x5D\x5E\x5F", 32)
		.absorb("\x00\x01\x02\x03", 4).hexdigest(),
		"20c570c31346f703c9ac36c61c03cb64c3970d0cfc787e9b79599d273a68d2f7"
		"f69d4cc3de9d104a351689f27cf6f5951f0103f33f4f24871024d9c27773a8dd");

	errors += !compare("KMAC128", digestpp::static_size::kmac128<256>()
		.set_key("\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4A\x4B\x4C\x4D\x4E\x4F"
			     "\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5A\x5B\x5C\x5D\x5E\x5F", 32)
		.absorb("\x00\x01\x02\x03", 4).hexdigest(),
		"e5780b0d3ea6f7d3a429c5706aa43a00fadbd7d49628839e3187243f456ee14e");

	errors += !compare("KMAC256", digestpp::static_size::kmac256<512>()
		.set_customization("My Tagged Application")
		.set_key("\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4A\x4B\x4C\x4D\x4E\x4F"
			     "\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5A\x5B\x5C\x5D\x5E\x5F", 32)
		.absorb("\x00\x01\x02\x03", 4).hexdigest(),
		"20c570c31346f703c9ac36c61c03cb64c3970d0cfc787e9b79599d273a68d2f7"
		"f69d4cc3de9d104a351689f27cf6f5951f0103f33f4f24871024d9c27773a8dd");

	errors += !compare("KMAC128-xof", digestpp::kmac128_xof()
		.set_key("\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4A\x4B\x4C\x4D\x4E\x4F"
			     "\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5A\x5B\x5C\x5D\x5E\x5F", 32)
		.absorb("\x00\x01\x02\x03", 4).hexsqueeze(32),
		"cd83740bbd92ccc8cf032b1481a0f4460e7ca9dd12b08a0c4031178bacd6ec35");

	errors += !compare("KMAC256-xof", digestpp::kmac256_xof()
		.set_customization("My Tagged Application")
		.set_key("\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4A\x4B\x4C\x4D\x4E\x4F"
			     "\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5A\x5B\x5C\x5D\x5E\x5F", 32)
		.absorb("\x00\x01\x02\x03", 4).hexsqueeze(64),
		"1755133f1534752aad0748f2c706fb5c784512cab835cd15676b16c0c6647fa9"
		"6faa7af634a0bf8ff6df39374fa00fad9a39e322a7c92065a64eb1fb0801eb2b");

	// ParallelHash (NIST SP 800-185) tests: runtime, static_size, XOF, edge cases, and OpenMP equivalence
	static_assert(can_set_block_size<digestpp::parallelhash128>::value, "runtime parallelhash128 must expose set_block_size");
	static_assert(can_set_block_size<digestpp::parallelhash256_xof>::value, "runtime parallelhash256_xof must expose set_block_size");
	static_assert(!can_set_block_size<digestpp::static_size::parallelhash128<256, 8192>>::value, "static_size parallelhash128 must disable set_block_size");
	static_assert(!can_set_block_size<digestpp::static_size::parallelhash256_xof<8192>>::value, "static_size parallelhash256_xof must disable set_block_size");
	{
		const char ph_sample[] =
			"\x00\x01\x02\x03\x04\x05\x06\x07\x10\x11\x12\x13\x14\x15\x16\x17"
			"\x20\x21\x22\x23\x24\x25\x26\x27";

		errors += !compare("ParallelHash128 B=8",
			digestpp::parallelhash128(256).set_block_size(8).absorb(ph_sample, 24).hexdigest(),
			"ba8dc1d1d979331d3f813603c67f72609ab5e44b94a0b8f9af46514454a2b4f5");
		errors += !compare("ParallelHash128 B=8 S",
			digestpp::parallelhash128(256).set_block_size(8).set_customization("My Tagged Application").absorb(ph_sample, 24).hexdigest(),
			"a0c45bce918799709a1c458ea7675bb429bad7530a988666298b624f93b6ab64");
		errors += !compare("ParallelHash256 B=8",
			digestpp::parallelhash256(512).set_block_size(8).absorb(ph_sample, 24).hexdigest(),
			"bc1ef124da34495e948ead207dd9842235da432d2bbc54b4c110e64c45110553"
			"1b7f2a3e0ce055c02805e7c2de1fb746af97a1dd01f43b824e31b87612410429");
		errors += !compare("ParallelHash256 B=8 S",
			digestpp::parallelhash256(512).set_block_size(8).set_customization("My Tagged Application").absorb(ph_sample, 24).hexdigest(),
			"eb1ef6d3c172319c30c79c74e2d30853b5add51c3c8e3762d18786b149890451"
			"e643b2fdcaaf073cab0a634d90d385d373ae9d756cecbab33836c8a3fa53dd1e");

		errors += !compare("static_size ParallelHash128<256,8>",
			digestpp::static_size::parallelhash128<256, 8>().absorb(ph_sample, 24).hexdigest(),
			"ba8dc1d1d979331d3f813603c67f72609ab5e44b94a0b8f9af46514454a2b4f5");
		errors += !compare("static_size ParallelHash256<512,8> S",
			digestpp::static_size::parallelhash256<512, 8>().set_customization("My Tagged Application").absorb(ph_sample, 24).hexdigest(),
			"eb1ef6d3c172319c30c79c74e2d30853b5add51c3c8e3762d18786b149890451"
			"e643b2fdcaaf073cab0a634d90d385d373ae9d756cecbab33836c8a3fa53dd1e");
		errors += !compare("ParallelHash128-XOF B=8",
			digestpp::parallelhash128_xof().set_block_size(8).absorb(ph_sample, 24).hexsqueeze(32),
			"fe47d661e49ffe5b7d999922c062356750caf552985b8e8ce6667f2727c3c8d3");
		errors += !compare("static_size ParallelHash128-XOF<8> S",
			digestpp::static_size::parallelhash128_xof<8>().set_customization("My Tagged Application").absorb(ph_sample, 24).hexsqueeze(32),
			"393d02931ffffe44ed2113eeb2174c467f1cdc618c94fe7f46d34c3cdffe0bd1");
		errors += !compare("static_size ParallelHash256-XOF<8>",
			digestpp::static_size::parallelhash256_xof<8>().absorb(ph_sample, 24).hexsqueeze(64),
			"c10a052722614684144d28474850b410757e3cba87651ba167a5cbddff7f4666"
			"75fbf84bcae7378ac444be681d729499afca667fb879348bfdda427863c82f1c");

		// set_block_size(0) must throw std::runtime_error
		bool threw_zero = false;
		try { digestpp::parallelhash128(256).set_block_size(0); }
		catch (const std::runtime_error&) { threw_zero = true; }
		if (!threw_zero) { std::cerr << "ParallelHash set_block_size(0) did not throw\n"; errors++; }

		// reset(false) keeps (B, S); reset(true) clears S and restores default B = 8192
		digestpp::parallelhash128 ph_r(256);
		ph_r.set_block_size(8).set_customization("My Tagged Application");
		std::string d1 = ph_r.absorb(ph_sample, 24).hexdigest();
		std::string d1_again = ph_r.hexdigest();
		errors += !compare("ParallelHash digest immutability", d1, d1_again);
		ph_r.reset(false);
		errors += !compare("ParallelHash reset(false)", ph_r.absorb(ph_sample, 24).hexdigest(), d1);
		ph_r.reset(true);
		errors += !compare("ParallelHash reset(true)",
			ph_r.absorb(ph_sample, 24).hexdigest(),
			digestpp::parallelhash128(256).absorb(ph_sample, 24).hexdigest());

		// Huge B = 1 MiB (verifies O(1) memory streaming) + large multi-block OpenMP equivalence (256 KiB, B=4096)
		std::vector<unsigned char> big_buf(256 * 1024 + 13);
		for (size_t i = 0; i < big_buf.size(); ++i)
			big_buf[i] = static_cast<unsigned char>((i * 131 + 17) & 0xff);

		std::string big_1m_oneshot = digestpp::parallelhash128(256).set_block_size(1048576).absorb(big_buf.data(), big_buf.size()).hexdigest();
		digestpp::parallelhash128 big_1m_stream(256);
		big_1m_stream.set_block_size(1048576);
		for (size_t off = 0; off < big_buf.size(); off += 4099)
			big_1m_stream.absorb(big_buf.data() + off, std::min<size_t>(4099, big_buf.size() - off));
		errors += !compare("ParallelHash128 B=1MiB streaming", big_1m_stream.hexdigest(), big_1m_oneshot);

		// Multi-block buffer (>= 64 KiB -> triggers OpenMP batch path when compiled with -fopenmp / /openmp)
		std::string big_par_128 = digestpp::parallelhash128(256).set_block_size(4096).absorb(big_buf.data(), big_buf.size()).hexdigest();
		digestpp::parallelhash128 big_seq_128(256);
		big_seq_128.set_block_size(4096);
		for (size_t off = 0; off < big_buf.size(); off += 137)
			big_seq_128.absorb(big_buf.data() + off, std::min<size_t>(137, big_buf.size() - off));
		errors += !compare("ParallelHash128 256KiB B=4096 chunked vs oneshot", big_par_128, big_seq_128.hexdigest());

		std::string big_par_256 = digestpp::parallelhash256(512).set_block_size(4096).set_customization("omp").absorb(big_buf.data(), big_buf.size()).hexdigest();
		digestpp::parallelhash256 big_seq_256(512);
		big_seq_256.set_block_size(4096).set_customization("omp");
		for (size_t off = 0; off < big_buf.size(); off += 251)
			big_seq_256.absorb(big_buf.data() + off, std::min<size_t>(251, big_buf.size() - off));
		errors += !compare("ParallelHash256 256KiB B=4096 chunked vs oneshot", big_par_256, big_seq_256.hexdigest());
	}

	// BLAKE3 comprehensive tests (all 3 modes, seek, streaming/OpenMP equivalence, error handling)
	{
		// Official empty-input vectors (from BLAKE3-team/BLAKE3 test_vectors.json)
		errors += !compare("BLAKE3 empty",
			digestpp::blake3().hexsqueeze(32),
			"af1349b9f5f9a1a6a0404dea36dcc9499bcb25c9adc112b7cc9a93cae41f3262");

		const std::string b3_key = "whats the Elvish word for friend";
		const std::string b3_ctx = "BLAKE3 2019-12-27 16:29:52 test vectors context";
		errors += !compare("BLAKE3 keyed empty",
			digestpp::blake3().set_key(b3_key).hexsqueeze(32),
			"92b2b75604ed3c761f9d6f62392c8a9227ad0ea3f09573e783f1498a4ed60d26");
		errors += !compare("BLAKE3 derive_key empty",
			digestpp::blake3().set_context(b3_ctx).hexsqueeze(32),
			"2cc39783c223154fea8dfb7c1b1660f2ac2dcbd1c1de8277b0b0dd39b7e50d7d");

		// Multi-chunk context (> 1024 bytes) works cleanly
		std::string long_ctx(2500, 'C');
		std::string kdf_long1 = digestpp::blake3().set_context(long_ctx).absorb("key-material").hexsqueeze(64);
		std::string kdf_long2 = digestpp::blake3().set_context(long_ctx.data(), long_ctx.size()).absorb("key-material").hexsqueeze(64);
		errors += !compare("BLAKE3 long context (>1024B)", kdf_long1, kdf_long2);

		// seek() tests: arbitrary offsets, before squeeze, backwards & forwards
		{
			digestpp::blake3 seq;
			seq.absorb("The quick brown fox jumps over the lazy dog");
			std::string full = seq.hexsqueeze(300);

			digestpp::blake3 sk;
			sk.absorb("The quick brown fox jumps over the lazy dog");
			// seek before any squeeze
			sk.seek(65);
			errors += !compare("BLAKE3 seek(65)", sk.hexsqueeze(70), full.substr(65 * 2, 70 * 2));
			// seek backwards to 0
			sk.seek(0);
			errors += !compare("BLAKE3 seek(0)", sk.hexsqueeze(32), full.substr(0, 64));
			// seek across 64-byte block boundary (offset 63, len 130)
			sk.seek(63);
			errors += !compare("BLAKE3 seek(63)", sk.hexsqueeze(130), full.substr(63 * 2, 130 * 2));
			// seek to exact block boundary (offset 128)
			sk.seek(128);
			errors += !compare("BLAKE3 seek(128)", sk.hexsqueeze(172), full.substr(128 * 2, 172 * 2));
			// absorb after seek must throw
			bool absorb_after_seek = false;
			try { sk.absorb("x"); }
			catch (const std::runtime_error&) { absorb_after_seek = true; }
			if (!absorb_after_seek)
			{
				std::cerr << "BLAKE3 absorb after seek did not throw" << std::endl;
				errors++;
			}
		}

		// reset(false) preserves key/context; reset(true) clears mode and allows switching
		{
			digestpp::blake3 h;
			h.set_key(b3_key);
			std::string k1 = h.absorb("abc").hexsqueeze(32);
			h.reset(false);
			errors += !compare("BLAKE3 reset(false) keeps key", h.absorb("abc").hexsqueeze(32), k1);
			h.reset(true);
			errors += !compare("BLAKE3 reset(true) clears key",
				h.absorb("abc").hexsqueeze(32),
				digestpp::blake3().absorb("abc").hexsqueeze(32));
			// Switching to context after reset(true) succeeds
			h.set_context(b3_ctx);
			std::string c1 = h.absorb("abc").hexsqueeze(32);
			h.reset(false);
			errors += !compare("BLAKE3 reset(false) keeps context", h.absorb("abc").hexsqueeze(32), c1);
			h.reset(true);
			// Switching back to key after reset(true) succeeds
			h.set_key(b3_key);
			errors += !compare("BLAKE3 reset(true) allows mode switch", h.absorb("abc").hexsqueeze(32), k1);
		}

		// Error checks: invalid key lengths and mutual exclusion of key + context
		{
			const size_t bad_lens[] = { 0, 1, 31, 33, 64 };
			for (size_t bl : bad_lens)
			{
				bool threw = false;
				try { digestpp::blake3().set_key(std::string(bl, 'k')); }
				catch (const std::runtime_error&) { threw = true; }
				if (!threw)
				{
					std::cerr << "BLAKE3 set_key(len=" << bl << ") did not throw" << std::endl;
					errors++;
				}
			}
			bool excl1 = false;
			try { digestpp::blake3().set_key(b3_key).set_context(b3_ctx); }
			catch (const std::runtime_error&) { excl1 = true; }
			if (!excl1)
			{
				std::cerr << "BLAKE3 set_key + set_context did not throw" << std::endl;
				errors++;
			}
			bool excl2 = false;
			try { digestpp::blake3().set_context(b3_ctx).set_key(b3_key); }
			catch (const std::runtime_error&) { excl2 = true; }
			if (!excl2)
			{
				std::cerr << "BLAKE3 set_context + set_key did not throw" << std::endl;
				errors++;
			}
			// nullptr with length 0 for absorb/set_context
			const unsigned char* nullp = nullptr;
			errors += !compare("BLAKE3 set_context(nullptr, 0)",
				digestpp::blake3().set_context(nullp, 0).absorb(nullp, 0).hexsqueeze(32),
				digestpp::blake3().set_context("").hexsqueeze(32));
		}

		// Large 256 KiB chunked-vs-oneshot equivalence (exercises OpenMP batching when -fopenmp / /openmp)
		{
			std::vector<unsigned char> big_buf(256 * 1024 + 37);
			for (size_t i = 0; i < big_buf.size(); ++i)
				big_buf[i] = static_cast<unsigned char>(i % 251);

			std::string oneshot = digestpp::blake3().absorb(big_buf.data(), big_buf.size()).hexsqueeze(131);
			const size_t steps[] = { 1, 7, 64, 1023, 1024, 1025, 4096 };
			for (size_t step : steps)
			{
				digestpp::blake3 h;
				for (size_t off = 0; off < big_buf.size(); off += step)
					h.absorb(big_buf.data() + off, std::min<size_t>(step, big_buf.size() - off));
				errors += !compare("BLAKE3 256KiB+37 chunked vs oneshot", oneshot, h.hexsqueeze(131));
			}

			// Also keyed 256 KiB chunked vs oneshot
			std::string keyed_oneshot = digestpp::blake3().set_key(b3_key).absorb(big_buf.data(), big_buf.size()).hexsqueeze(64);
			digestpp::blake3 keyed_chunked;
			keyed_chunked.set_key(b3_key);
			for (size_t off = 0; off < big_buf.size(); off += 137)
				keyed_chunked.absorb(big_buf.data() + off, std::min<size_t>(137, big_buf.size() - off));
			errors += !compare("BLAKE3 keyed 256KiB+37 chunked vs oneshot", keyed_oneshot, keyed_chunked.hexsqueeze(64));
		}
	}

	errors += !compare("LSH256/256", digestpp::lsh256(256).absorb(ts).hexdigest(),
		"f8025b61eb10d80a7f03ccfb906222a0645bb175fdeee9595f223936edbf7070");

	errors += !compare("LSH512/256", digestpp::lsh512(256).absorb(ts).hexdigest(),
		"5e4ebe2017e84f35420bda7486ebbd791e0ece579cc18e49341b9a526466e633");

	errors += !compare("LSH256/256", digestpp::static_size::lsh256<256>().absorb(ts).hexdigest(),
		"f8025b61eb10d80a7f03ccfb906222a0645bb175fdeee9595f223936edbf7070");

	errors += !compare("LSH512/256", digestpp::static_size::lsh512<256>().absorb(ts).hexdigest(),
		"5e4ebe2017e84f35420bda7486ebbd791e0ece579cc18e49341b9a526466e633");

	errors += !compare("BLAKE2BP/512", digestpp::blake2bp().hexdigest(),
"b5ef811a8038f70b628fa8b294daae7492b1ebe343a80eaabbf1f6ae664dd67b9d90b0120791eab81dc96985f28849f6a305186a85501b405114bfa678df9380");

	errors += !compare("BLAKE2SP/512", digestpp::blake2sp().hexdigest(),
	"dd0e891776933f43c7d032b08a917e25741f8aa9a12c12e1cac8801500f2ca4f");

	errors += !compare("BLAKE2BP/512", digestpp::blake2bp().absorb(ts).hexdigest(),
"f10e0523631699102c63412c0701fa19f6550fbac0e9c035803c6033b50465222bb92ee0af0dad53edca32f0e08a72c077a6cafc6f4d24a7fb649079d47ce089");

	errors += !compare("BLAKE2BP/256", digestpp::blake2bp(256).absorb(ts).hexdigest(),
"4184d2acbcce03adc3b8f2fccd1ae3d6ced3aa0b051ae648f6986bb46579a0cf");

	errors += !compare("BLAKE2BP/256", digestpp::static_size::blake2bp<256>().absorb(ts).hexdigest(),
"4184d2acbcce03adc3b8f2fccd1ae3d6ced3aa0b051ae648f6986bb46579a0cf");

	errors += !compare("BLAKE2SP/256", digestpp::blake2sp(256).absorb(ts).hexdigest(),
	"cf192976714bb648e72b29fa90e6bf0fbc5bf2efe7d5c26ed8ff34e855368691");

	errors += !compare("BLAKE2SP/256", digestpp::static_size::blake2sp<256>().absorb(ts).hexdigest(),
	"cf192976714bb648e72b29fa90e6bf0fbc5bf2efe7d5c26ed8ff34e855368691");

	errors += !compare("BLAKE2SP/128", digestpp::blake2sp(128).absorb(ts).hexdigest(),
	"379d86c91467e6234a4a8d764d4c5c40");

	const char* hex = "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F404142434445464748494A4B4C4D4E4F505152535455565758595A5B5C5D5E5F606162636465666768696A6B6C6D6E6F707172737475767778797A7B7C7D7E7F808182838485868788898A8B8C8D8E8F909192939495969798999A9B9C9D9E9FA0A1A2A3A4A5A6A7A8A9AAABACADAEAFB0B1B2B3B4B5B6B7B8B9BABBBCBDBEBFC0C1C2C3C4C5C6C7C8C9CACBCCCDCECFD0D1D2D3D4D5D6D7D8D9DADBDCDDDEDFE0E1E2E3E4E5E6E7E8E9EAEBECEDEEEFF0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFFFFFE";

	unsigned char key[2];
	key[0] = 0;
	key[1] = 1;
	errors += !compare("BLAKE2SP/256", digestpp::blake2sp(256).absorb(hex, 4100).hexdigest(),
		"04530d08da46ba1fc73c675d1a32d9e7a6570f5268ce1536d221e217d1bd98a2");
	errors += !compare("BLAKE2SP/256", digestpp::blake2sp(256).absorb(hex, 511).hexdigest(),
		"bbb2fb4774fc894ad2972dcd5a0c2d2b8a7baac18d33177172b70a6f6aec9c86");
	errors += !compare("BLAKE2SP/256", digestpp::blake2sp(256).absorb(hex, 512).hexdigest(),
		"c1198319797f84f938e1e582175206a8999dcb41d5929ba4846a96750d6a8dc8");
	errors += !compare("BLAKE2SP/256", digestpp::blake2sp(256).absorb(hex, 513).hexdigest(),
		"91da37c990a8a9f8744c96394330ee82efbe29e39e45543de771ad6a95aad3cb");
	errors += !compare("BLAKE2SP/256", digestpp::blake2sp(256).set_key(key, sizeof(key)).absorb(hex, 513).hexdigest(),
		"e6ec2fae4a044d4e002470f98e77d73d1c981d60512e4f2a2ba2f7c486365c28");

	// Verify reset(true) preserves BLAKE2bp / BLAKE2sp tree parameters (F-04)
	{
		digestpp::blake2bp bp(512);
		std::string bp_unkeyed = bp.absorb(ts).hexdigest();
		bp.reset(true);
		errors += !compare("BLAKE2BP/512 reset(true) unkeyed", bp.absorb(ts).hexdigest(), bp_unkeyed);
		bp.reset(true);
		bp.set_key(key, sizeof(key));
		std::string bp_keyed_ref = digestpp::blake2bp(512).set_key(key, sizeof(key)).absorb(ts).hexdigest();
		errors += !compare("BLAKE2BP/512 reset(true) keyed", bp.absorb(ts).hexdigest(), bp_keyed_ref);
		bp.reset(true);
		errors += !compare("BLAKE2BP/512 reset(true) after key", bp.absorb(ts).hexdigest(), bp_unkeyed);

		digestpp::blake2sp sp(256);
		std::string sp_unkeyed = sp.absorb(hex, 513).hexdigest();
		sp.reset(true);
		errors += !compare("BLAKE2SP/256 reset(true) unkeyed", sp.absorb(hex, 513).hexdigest(), sp_unkeyed);
		sp.reset(true);
		sp.set_key(key, sizeof(key));
		errors += !compare("BLAKE2SP/256 reset(true) keyed", sp.absorb(hex, 513).hexdigest(),
			"e6ec2fae4a044d4e002470f98e77d73d1c981d60512e4f2a2ba2f7c486365c28");
		sp.reset(true);
		errors += !compare("BLAKE2SP/256 reset(true) after key", sp.absorb(hex, 513).hexdigest(), sp_unkeyed);

		digestpp::static_size::blake2bp<256> sbp;
		std::string sbp_unkeyed = sbp.absorb(ts).hexdigest();
		sbp.reset(true);
		errors += !compare("static BLAKE2BP/256 reset(true)", sbp.absorb(ts).hexdigest(), sbp_unkeyed);

		digestpp::static_size::blake2sp<256> ssp;
		std::string ssp_unkeyed = ssp.absorb(ts).hexdigest();
		ssp.reset(true);
		errors += !compare("static BLAKE2SP/256 reset(true)", ssp.absorb(ts).hexdigest(), ssp_unkeyed);
	}

	// Verify parameter clearing on ascon_cxof::reset(true) and blake2 set_salt/set_personalization (F-08)
	{
		digestpp::ascon_cxof cxof;
		std::string uncustomized = digestpp::ascon_cxof().absorb(ts).hexsqueeze(64);
		cxof.set_customization("domain-sep");
		std::string customized = cxof.absorb(ts).hexsqueeze(64);
		if (customized == uncustomized)
		{
			std::cerr << "ASCON-CXOF error: customization had no effect" << std::endl;
			errors++;
		}
		cxof.reset(true);
		errors += !compare("ASCON-CXOF reset(true)", cxof.absorb(ts).hexsqueeze(64), uncustomized);

		std::string b2b_plain = digestpp::blake2b(256).absorb(ts).hexdigest();
		digestpp::blake2b b2b(256);
		b2b.set_salt("0123456789abcdef");
		b2b.set_personalization("fedcba9876543210");
		b2b.set_salt("", 0);
		b2b.set_personalization(static_cast<const unsigned char*>(nullptr), 0);
		errors += !compare("BLAKE2B clear salt/personalization", b2b.absorb(ts).hexdigest(), b2b_plain);

		std::string b2s_plain = digestpp::blake2s(256).absorb(ts).hexdigest();
		digestpp::blake2s b2s(256);
		b2s.set_salt("01234567");
		b2s.set_personalization("76543210");
		b2s.set_salt(std::string());
		b2s.set_personalization(std::string());
		errors += !compare("BLAKE2S clear salt/personalization", b2s.absorb(ts).hexdigest(), b2s_plain);
	}

	// Verify absorb(IT, IT) accepts byte iterators and rejects non-byte iterators (F-11)
	{
		static_assert(can_absorb_iter<digestpp::sha256, const char*>::value, "const char* should be accepted");
		static_assert(can_absorb_iter<digestpp::sha256, unsigned char*>::value, "unsigned char* should be accepted");
		static_assert(can_absorb_iter<digestpp::sha256, std::vector<signed char>::const_iterator>::value, "signed char iter should be accepted");
		static_assert(can_absorb_iter<digestpp::sha256, std::string::const_iterator>::value, "std::string iter should be accepted");
		static_assert(!can_absorb_iter<digestpp::sha256, std::vector<uint32_t>::iterator>::value, "uint32_t iter must be rejected");
		static_assert(!can_absorb_iter<digestpp::sha256, std::wstring::const_iterator>::value, "wstring iter must be rejected");
		static_assert(!can_absorb_iter<digestpp::sha256, const int*>::value, "const int* must be rejected");
		static_assert(!can_absorb_iter<digestpp::sha256, const uint16_t*>::value, "const uint16_t* must be rejected");
#if (defined(_HAS_STD_BYTE) && _HAS_STD_BYTE) || (defined(__cpp_lib_byte) && __cpp_lib_byte >= 201603)
		static_assert(can_absorb_iter<digestpp::sha256, std::vector<std::byte>::const_iterator>::value, "std::byte iter should be accepted");
		std::vector<std::byte> bvec = { std::byte{0x61}, std::byte{0x62}, std::byte{0x63} };
		errors += !compare("SHA256 std::byte iter", digestpp::sha256().absorb(bvec.begin(), bvec.end()).hexdigest(),
			digestpp::sha256().absorb("abc").hexdigest());
#endif
	}

	// Verify KMAC unkeyed / reset(true) / set_key(empty) equivalence (F-13)
	{
		std::string kmac128_unkeyed = digestpp::kmac128(256).absorb(ts).hexdigest();
		digestpp::kmac128 k128(256);
		k128.set_key("secret-key");
		k128.reset(true);
		errors += !compare("KMAC128 reset(true)", k128.absorb(ts).hexdigest(), kmac128_unkeyed);
		k128.set_key("secret-key");
		k128.set_key(static_cast<const unsigned char*>(nullptr), 0);
		errors += !compare("KMAC128 clear key", k128.absorb(ts).hexdigest(), kmac128_unkeyed);

		std::string kmac256_unkeyed = digestpp::kmac256(256).absorb(ts).hexdigest();
		digestpp::kmac256 k256(256);
		k256.set_key("secret-key");
		k256.reset(true);
		errors += !compare("KMAC256 reset(true)", k256.absorb(ts).hexdigest(), kmac256_unkeyed);
	}

	// Verify absorb(std::istream&) normal reads and error handling
	{
		// Small, exact 64 KiB, and > 64 KiB streams
		for (size_t sz : { size_t(0), size_t(43), size_t(65536), size_t(70000) })
		{
			std::string data(sz, 'x');
			std::istringstream iss(data);
			errors += !compare("SHA256 istream",
				digestpp::sha256().absorb(iss).hexdigest(),
				digestpp::sha256().absorb(data).hexdigest());
		}

		// Unopened ifstream (failbit without eofbit) must throw std::runtime_error
		{
			std::ifstream missing;
			missing.setstate(std::ios::failbit);
			bool threw = false;
			try
			{
				digestpp::sha256().absorb(missing);
			}
			catch (const std::runtime_error&)
			{
				threw = true;
			}
			if (!threw)
			{
				std::cerr << "SHA256 istream error: failed stream did not throw" << std::endl;
				errors++;
			}
		}

		// Mid-stream I/O error (badbit after partial read < 64 KiB and > 64 KiB) must throw std::runtime_error
		for (size_t fail_at : { size_t(1024), size_t(70000) })
		{
			failing_streambuf sbuf(fail_at);
			std::istream bad_stream(&sbuf);
			bool threw = false;
			try
			{
				digestpp::sha256().absorb(bad_stream);
			}
			catch (const std::runtime_error&)
			{
				threw = true;
			}
			if (!threw)
			{
				std::cerr << "SHA256 istream error: badbit at " << fail_at << " did not throw" << std::endl;
				errors++;
			}
		}
	}

	// Verify hasher::digest(T*, size_t) supports all byte types and rejects nullptr / undersized buffers (F-14)
	{
		digestpp::sha256 h;
		h.absorb(ts);
		unsigned char ubuf[32] = {};
		char cbuf[32] = {};
		signed char sbuf[32] = {};
		h.digest(ubuf, sizeof(ubuf));
		h.digest(cbuf, sizeof(cbuf));
		h.digest(sbuf, sizeof(sbuf));
		if (memcmp(ubuf, cbuf, 32) != 0 || memcmp(ubuf, sbuf, 32) != 0)
		{
			std::cerr << "SHA256 digest(T*, size_t) mismatch across byte types" << std::endl;
			errors++;
		}
#if (defined(_HAS_STD_BYTE) && _HAS_STD_BYTE) || (defined(__cpp_lib_byte) && __cpp_lib_byte >= 201603)
		std::byte bbuf[32] = {};
		h.digest(bbuf, sizeof(bbuf));
		if (memcmp(ubuf, bbuf, 32) != 0)
		{
			std::cerr << "SHA256 digest(std::byte*, size_t) mismatch" << std::endl;
			errors++;
		}
#endif
		bool null_threw = false;
		try { h.digest(static_cast<char*>(nullptr), 32); }
		catch (const std::runtime_error&) { null_threw = true; }
		if (!null_threw)
		{
			std::cerr << "SHA256 digest(nullptr, 32) did not throw" << std::endl;
			errors++;
		}
		bool small_threw = false;
		try { h.digest(cbuf, 16); }
		catch (const std::runtime_error&) { small_threw = true; }
		if (!small_threw)
		{
			std::cerr << "SHA256 digest(cbuf, 16) did not throw" << std::endl;
			errors++;
		}
	}

	// Verify remaining F-14 fixes: Ascon-CXOF customization limit, BLAKE2X limits, static_size::skein ctor
	{
		// Ascon-CXOF128 allows up to 256 bytes, rejects > 256 bytes
		digestpp::ascon_cxof cxof;
		cxof.set_customization(std::string(256, 'a'));
		bool cxof_threw = false;
		try { cxof.set_customization(std::string(257, 'a')); }
		catch (const std::runtime_error&) { cxof_threw = true; }
		if (!cxof_threw)
		{
			std::cerr << "ASCON-CXOF error: customization > 256 bytes did not throw" << std::endl;
			errors++;
		}

		// BLAKE2X fixed-length limits: BLAKE2Xs up to 65534 bytes (524272 bits), BLAKE2Xb > 2046 bytes allowed
		{
			digestpp::blake2xs b2xs_ok(600 * 8); // previously rejected at 510 bytes
			std::string d = b2xs_ok.absorb("x").hexdigest();
			if (d.size() != 600 * 2)
			{
				std::cerr << "BLAKE2XS 600-byte digest unexpected length" << std::endl;
				errors++;
			}
			bool b2xs_threw = false;
			try { digestpp::blake2xs b2xs_bad(65535 * 8); (void)b2xs_bad; }
			catch (const std::runtime_error&) { b2xs_threw = true; }
			if (!b2xs_threw)
			{
				std::cerr << "BLAKE2XS error: > 65534 bytes did not throw" << std::endl;
				errors++;
			}

			digestpp::blake2xb b2xb_ok(3000 * 8); // previously rejected at 2046 bytes
			std::string db = b2xb_ok.absorb("x").hexdigest();
			if (db.size() != 3000 * 2)
			{
				std::cerr << "BLAKE2XB 3000-byte digest unexpected length" << std::endl;
				errors++;
			}
		}

		// static_size::skein* must not accept a runtime hashsize constructor argument
		static_assert(!std::is_constructible<digestpp::static_size::skein256<256>, size_t>::value, "static_size::skein256 must not accept runtime size");
		static_assert(!std::is_constructible<digestpp::static_size::skein512<512>, size_t>::value, "static_size::skein512 must not accept runtime size");
		static_assert(!std::is_constructible<digestpp::static_size::skein1024<512>, size_t>::value, "static_size::skein1024 must not accept runtime size");
	}

	// Verify zero-length nullptr inputs across absorb, squeeze, and all raw-pointer mixins (F-12)
	{
		const unsigned char* nullp = nullptr;
		std::vector<unsigned char> out;
		errors += !compare("SHA256 absorb(nullptr, 0)",
			digestpp::sha256().absorb(nullp, 0).hexdigest(),
			digestpp::sha256().hexdigest());
		digestpp::shake256 sh;
		sh.absorb(nullp, 0);
		sh.squeeze(0, std::back_inserter(out));
		errors += !compare("SHAKE256 nullptr/0", sh.hexsqueeze(32), digestpp::shake256().hexsqueeze(32));
		errors += !compare("ASCON-CXOF nullptr/0",
			digestpp::ascon_cxof().set_customization(nullp, 0).absorb(nullp, 0).hexsqueeze(32),
			digestpp::ascon_cxof().hexsqueeze(32));
		errors += !compare("BLAKE nullptr/0",
			digestpp::blake(256).set_salt(nullp, 0).absorb(nullp, 0).hexdigest(),
			digestpp::blake(256).hexdigest());
		errors += !compare("BLAKE2B nullptr/0",
			digestpp::blake2b(256).set_salt(nullp, 0).set_personalization(nullp, 0).set_key(nullp, 0).absorb(nullp, 0).hexdigest(),
			digestpp::blake2b(256).hexdigest());
		errors += !compare("cSHAKE256 nullptr/0",
			digestpp::cshake256().set_function_name(nullp, 0).set_customization(nullp, 0).absorb(nullp, 0).hexsqueeze(32),
			digestpp::cshake256().hexsqueeze(32));
		errors += !compare("ECHO nullptr/0",
			digestpp::echo(256).set_salt(nullp, 0).absorb(nullp, 0).hexdigest(),
			digestpp::echo(256).hexdigest());
		errors += !compare("K12 nullptr/0",
			digestpp::k12().set_customization(nullp, 0).absorb(nullp, 0).hexsqueeze(32),
			digestpp::k12().hexsqueeze(32));
		errors += !compare("KMAC256 nullptr/0",
			digestpp::kmac256(256).set_key(nullp, 0).set_customization(nullp, 0).absorb(nullp, 0).hexdigest(),
			digestpp::kmac256(256).hexdigest());
		errors += !compare("Skein512 nullptr/0",
			digestpp::skein512(256).set_personalization(nullp, 0).set_key(nullp, 0).set_nonce(nullp, 0).absorb(nullp, 0).hexdigest(),
			digestpp::skein512(256).hexdigest());
	}

	// Verify endianness detection macro and byte-order helpers
	{
		uint32_t probe = 0x01020304u;
		unsigned char probe_bytes[4];
		std::memcpy(probe_bytes, &probe, sizeof(probe));
		bool runtime_be = (probe_bytes[0] == 0x01u);
		if (runtime_be != (DIGESTPP_BIG_ENDIAN != 0))
		{
			std::cerr << "DIGESTPP_BIG_ENDIAN mismatch with runtime byte order!" << std::endl;
			errors++;
		}

		// Unaligned load_le / load_be / store_le / store_be for 16, 32, 64-bit
		unsigned char raw[16] = {
			0xff, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
			0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
		};
		if (digestpp::detail::load_le<uint16_t>(raw + 1) != 0x0201u ||
			digestpp::detail::load_be<uint16_t>(raw + 1) != 0x0102u ||
			digestpp::detail::load_le<uint32_t>(raw + 1) != 0x04030201u ||
			digestpp::detail::load_be<uint32_t>(raw + 1) != 0x01020304u ||
			digestpp::detail::load_le<uint64_t>(raw + 3) != 0x0a09080706050403ull ||
			digestpp::detail::load_be<uint64_t>(raw + 3) != 0x030405060708090aull)
		{
			std::cerr << "load_le/load_be unaligned test failed" << std::endl;
			errors++;
		}

		unsigned char tmp[16];
		std::memset(tmp, 0, sizeof(tmp));
		digestpp::detail::store_le<uint16_t>(tmp + 1, 0x0201u);
		digestpp::detail::store_be<uint16_t>(tmp + 3, 0x0304u);
		digestpp::detail::store_le<uint32_t>(tmp + 5, 0x08070605u);
		digestpp::detail::store_be<uint64_t>(tmp + 7, 0x0708090a0b0c0d0eull);
		if (tmp[1] != 0x01 || tmp[2] != 0x02 || tmp[3] != 0x03 || tmp[4] != 0x04 ||
			tmp[5] != 0x05 || tmp[6] != 0x06 || tmp[7] != 0x07 || tmp[14] != 0x0e)
		{
			std::cerr << "store_le/store_be unaligned test failed" << std::endl;
			errors++;
		}

		uint32_t blk32[3];
		digestpp::detail::load_le_block(blk32, raw + 1, 3);
		if (blk32[0] != 0x04030201u || blk32[1] != 0x08070605u || blk32[2] != 0x0c0b0a09u)
		{
			std::cerr << "load_le_block<uint32_t> test failed" << std::endl;
			errors++;
		}

		// Exhaustive slice tests for store_le_bytes and store_be_bytes (uint32_t & uint64_t)
		const uint32_t w32[4] = { 0x01020304u, 0x11121314u, 0x21222324u, 0x31323334u };
		const unsigned char exp_le32[16] = {
			0x04, 0x03, 0x02, 0x01, 0x14, 0x13, 0x12, 0x11,
			0x24, 0x23, 0x22, 0x21, 0x34, 0x33, 0x32, 0x31
		};
		const unsigned char exp_be32[16] = {
			0x01, 0x02, 0x03, 0x04, 0x11, 0x12, 0x13, 0x14,
			0x21, 0x22, 0x23, 0x24, 0x31, 0x32, 0x33, 0x34
		};
		for (size_t off = 0; off <= 16; ++off)
		{
			for (size_t len = 0; len <= 16 - off; ++len)
			{
				unsigned char out[18];
				std::memset(out, 0xaa, sizeof(out));
				digestpp::detail::store_le_bytes(out + 1, w32, off, len);
				if (out[0] != 0xaa || out[len + 1] != 0xaa || (len && std::memcmp(out + 1, exp_le32 + off, len) != 0))
				{
					std::cerr << "store_le_bytes<uint32_t> failed at off=" << off << " len=" << len << std::endl;
					errors++;
				}
				std::memset(out, 0x55, sizeof(out));
				digestpp::detail::store_be_bytes(out + 1, w32, off, len);
				if (out[0] != 0x55 || out[len + 1] != 0x55 || (len && std::memcmp(out + 1, exp_be32 + off, len) != 0))
				{
					std::cerr << "store_be_bytes<uint32_t> failed at off=" << off << " len=" << len << std::endl;
					errors++;
				}
			}
		}

		const uint64_t w64[3] = { 0x0102030405060708ull, 0x1112131415161718ull, 0x2122232425262728ull };
		const unsigned char exp_le64[24] = {
			0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
			0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11,
			0x28, 0x27, 0x26, 0x25, 0x24, 0x23, 0x22, 0x21
		};
		const unsigned char exp_be64[24] = {
			0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
			0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
			0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28
		};
		for (size_t off = 0; off <= 24; ++off)
		{
			for (size_t len = 0; len <= 24 - off; ++len)
			{
				unsigned char out[26];
				std::memset(out, 0xcc, sizeof(out));
				digestpp::detail::store_le_bytes(out + 1, w64, off, len);
				if (out[0] != 0xcc || out[len + 1] != 0xcc || (len && std::memcmp(out + 1, exp_le64 + off, len) != 0))
				{
					std::cerr << "store_le_bytes<uint64_t> failed at off=" << off << " len=" << len << std::endl;
					errors++;
				}
				std::memset(out, 0x33, sizeof(out));
				digestpp::detail::store_be_bytes(out + 1, w64, off, len);
				if (out[0] != 0x33 || out[len + 1] != 0x33 || (len && std::memcmp(out + 1, exp_be64 + off, len) != 0))
				{
					std::cerr << "store_be_bytes<uint64_t> failed at off=" << off << " len=" << len << std::endl;
					errors++;
				}
			}
		}
	}

	// Verify hexdigest() and hexsqueeze() are unaffected by custom global std::locale grouping
	{
		struct group_by_one_numpunct : std::numpunct<char>
		{
		protected:
			char do_thousands_sep() const override { return ','; }
			std::string do_grouping() const override { return "\1"; }
		};
		struct locale_guard
		{
			std::locale prev;
			explicit locale_guard(const std::locale& loc) : prev(std::locale::global(loc)) {}
			~locale_guard() { std::locale::global(prev); }
		};

		const std::string expected_skein1024 = digestpp::skein1024(1024).absorb("abc").hexdigest();
		locale_guard guard(std::locale(std::locale::classic(), new group_by_one_numpunct()));
		errors += !compare("SHA256 hexdigest under custom locale",
			digestpp::sha256().absorb("abc").hexdigest(),
			"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
		errors += !compare("Skein1024(>64B) hexdigest under custom locale",
			digestpp::skein1024(1024).absorb("abc").hexdigest(),
			expected_skein1024);
		errors += !compare("SHAKE256 hexsqueeze under custom locale",
			digestpp::shake256().absorb("abc").hexsqueeze(32),
			"483366601360a8771c6863080cc4114d8db44530f8f1e1ee4f94ea37e78b5739");
		errors += !compare("SHAKE256 hexsqueeze(0) under custom locale",
			digestpp::shake256().absorb("abc").hexsqueeze(0),
			"");
	}

	// Verify digestpp::constant_time_equal across all overloads and edge cases
	{
		const std::string h1 = digestpp::sha256().absorb("abc").hexdigest();
		std::string h2 = h1;
		if (!digestpp::constant_time_equal(h1, h2))
		{
			std::cerr << "constant_time_equal failed on equal strings" << std::endl;
			errors++;
		}
		// Flip first, middle, and last characters
		for (size_t idx : { static_cast<size_t>(0), h2.size() / 2, h2.size() - 1 })
		{
			h2[idx] ^= 0x01;
			if (digestpp::constant_time_equal(h1, h2))
			{
				std::cerr << "constant_time_equal returned true on string diff at " << idx << std::endl;
				errors++;
			}
			h2[idx] ^= 0x01;
		}
		// Different lengths and empty strings
		if (digestpp::constant_time_equal(h1, h1.substr(0, h1.size() - 1)) ||
			!digestpp::constant_time_equal(std::string(), std::string()))
		{
			std::cerr << "constant_time_equal string length/empty check failed" << std::endl;
			errors++;
		}
		// Raw byte pointers (char, unsigned char, signed char), nullptr, and zero-length
		const unsigned char* nullp = nullptr;
		const unsigned char b1[4] = { 0x00, 0x7f, 0x80, 0xff };
		const unsigned char b2[4] = { 0x00, 0x7f, 0x80, 0xff };
		const unsigned char b3[4] = { 0x00, 0x7f, 0x80, 0xfe };
		if (!digestpp::constant_time_equal(nullp, nullp, 0) ||
			!digestpp::constant_time_equal(b1, nullp, 0) ||
			digestpp::constant_time_equal(b1, nullp, 4) ||
			digestpp::constant_time_equal(nullp, b1, 4) ||
			!digestpp::constant_time_equal(b1, b2, 4) ||
			digestpp::constant_time_equal(b1, b3, 4))
		{
			std::cerr << "constant_time_equal raw pointer check failed" << std::endl;
			errors++;
		}
		const signed char sb1[3] = { -128, 0, 127 };
		const signed char sb2[3] = { -128, 0, 127 };
		const signed char sb3[3] = { -127, 0, 127 };
		if (!digestpp::constant_time_equal(sb1, sb2, 3) ||
			digestpp::constant_time_equal(sb1, sb3, 3))
		{
			std::cerr << "constant_time_equal signed char check failed" << std::endl;
			errors++;
		}
		// std::vector and std::array overloads
		std::vector<unsigned char> v1(b1, b1 + 4), v2(b2, b2 + 4), v3(b3, b3 + 4), vshort(b1, b1 + 3);
		if (!digestpp::constant_time_equal(v1, v2) ||
			digestpp::constant_time_equal(v1, v3) ||
			digestpp::constant_time_equal(v1, vshort))
		{
			std::cerr << "constant_time_equal std::vector check failed" << std::endl;
			errors++;
		}
		std::array<unsigned char, 4> a1 = { { 0x00, 0x7f, 0x80, 0xff } };
		std::array<unsigned char, 4> a2 = a1;
		std::array<unsigned char, 4> a3 = { { 0x01, 0x7f, 0x80, 0xff } };
		if (!digestpp::constant_time_equal(a1, a2) ||
			digestpp::constant_time_equal(a1, a3))
		{
			std::cerr << "constant_time_equal std::array check failed" << std::endl;
			errors++;
		}
		// Non-byte types must be rejected (SFINAE)
		static_assert(std::is_same<decltype(digestpp::constant_time_equal(h1, h2)), bool>::value, "must return bool");
	}

	// Verify shared constant-time primitives (bitplane transpose, bitsliced AES S-box on all 256 bytes, SWAR MixColumn)
	{
		static const unsigned char aes_sbox[256] = {
			0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
			0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
			0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
			0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
			0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
			0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
			0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
			0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
			0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
			0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
			0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
			0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
			0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
			0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
			0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
			0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
		};

		for (size_t batch = 0; batch < 4; ++batch)
		{
			uint64_t words[8] = {};
			uint64_t orig[8] = {};
			for (size_t w = 0; w < 8; ++w)
			{
				uint64_t v = 0;
				for (size_t b = 0; b < 8; ++b)
				{
					uint64_t byte_val = static_cast<uint64_t>(batch * 64 + w * 8 + b);
					v |= byte_val << (8 * b);
				}
				words[w] = v;
				orig[w] = v;
			}
			// Transpose involution check
			digestpp::detail::to_bitplanes_64(words);
			digestpp::detail::from_bitplanes_64(words);
			for (size_t w = 0; w < 8; ++w)
			{
				if (words[w] != orig[w])
				{
					std::cerr << "ct_primitives transpose involution failed at batch " << batch << " word " << w << std::endl;
					errors++;
				}
			}
			// Bitsliced GF(2^8) doubling exhaustive check (0x1b and 0x1d) vs SWAR
			uint64_t x1b[8], x1d[8];
			memcpy(x1b, orig, sizeof(x1b));
			memcpy(x1d, orig, sizeof(x1d));
			digestpp::detail::to_bitplanes_64(x1b);
			digestpp::detail::ct_xtime_bs<0x1b>(x1b);
			digestpp::detail::from_bitplanes_64(x1b);
			digestpp::detail::to_bitplanes_64(x1d);
			digestpp::detail::ct_xtime_bs<0x1d>(x1d);
			digestpp::detail::from_bitplanes_64(x1d);
			for (size_t w = 0; w < 8; ++w)
			{
				if (x1b[w] != digestpp::detail::gf256_xtime_swar<0x1b>(orig[w]))
				{
					std::cerr << "ct_xtime_bs<0x1b> mismatch at batch " << batch << " word " << w << std::endl;
					errors++;
				}
				if (x1d[w] != digestpp::detail::gf256_xtime_swar<0x1d>(orig[w]))
				{
					std::cerr << "ct_xtime_bs<0x1d> mismatch at batch " << batch << " word " << w << std::endl;
					errors++;
				}
			}
			// Bitsliced AES S-box exhaustive check
			digestpp::detail::ct_aes_sub_bytes_64(words);
			for (size_t w = 0; w < 8; ++w)
			{
				for (size_t b = 0; b < 8; ++b)
				{
					size_t idx = batch * 64 + w * 8 + b;
					unsigned char actual = static_cast<unsigned char>((words[w] >> (8 * b)) & 0xffu);
					if (actual != aes_sbox[idx])
					{
						std::cerr << "ct_aes_sub_bytes_64 mismatch at index " << idx << std::endl;
						errors++;
					}
				}
			}
		}

		// FIPS 197 MixColumns test vectors (packed little-endian: c0 | (c1<<8) | (c2<<16) | (c3<<24))
		if (digestpp::detail::ct_aes_mix_column(0x00000063u) != 0xa56363c6u ||
			digestpp::detail::ct_aes_mix_column(0x455313dbu) != 0xbca14d8eu ||
			digestpp::detail::ct_aes_mix_column(0xc6c6c6c6u) != 0xc6c6c6c6u)
		{
			std::cerr << "ct_aes_mix_column test vector mismatch" << std::endl;
			errors++;
		}

		// SWAR GF(2^8) doubling checks (0x1b AES/Groestl, 0x1d Whirlpool/Kupyna)
		if (digestpp::detail::gf256_xtime_swar<0x1b>(0x80817f0100ff5753ull) != 0x1b19fe0200e5aea6ull ||
			digestpp::detail::gf256_xtime_swar<0x1d>(0x80817f0100ff5753ull) != 0x1d1ffe0200e3aea6ull)
		{
			std::cerr << "gf256_xtime_swar test vector mismatch" << std::endl;
			errors++;
		}

#if DIGESTPP_CONSTANT_TIME
		// Whirlpool CT bitsliced S-box spot check
		uint64_t wp_s[8] = { 0x000000ff52060100ull, 0, 0, 0, 0, 0, 0, 0 };
		digestpp::detail::to_bitplanes_64(wp_s);
		digestpp::detail::whirlpool_functions::ct_whirlpool_sbox_bitsliced(wp_s);
		digestpp::detail::from_bitplanes_64(wp_s);
		if ((wp_s[0] & 0x000000ffffffffffull) != 0x00000086aa012318ull)
		{
			std::cerr << "ct_whirlpool_sbox_bitsliced test vector mismatch" << std::endl;
			errors++;
		}

		// Kupyna CT bitsliced S-box exhaustive 4 x 256 verification (DSTU 7564:2014 pi0..pi3)
		{
			static const unsigned char kupyna_sbox[4][256] = {
				{
					0xa8, 0x43, 0x5f, 0x06, 0x6b, 0x75, 0x6c, 0x59, 0x71, 0xdf, 0x87, 0x95, 0x17, 0xf0, 0xd8, 0x09,
					0x6d, 0xf3, 0x1d, 0xcb, 0xc9, 0x4d, 0x2c, 0xaf, 0x79, 0xe0, 0x97, 0xfd, 0x6f, 0x4b, 0x45, 0x39,
					0x3e, 0xdd, 0xa3, 0x4f, 0xb4, 0xb6, 0x9a, 0x0e, 0x1f, 0xbf, 0x15, 0xe1, 0x49, 0xd2, 0x93, 0xc6,
					0x92, 0x72, 0x9e, 0x61, 0xd1, 0x63, 0xfa, 0xee, 0xf4, 0x19, 0xd5, 0xad, 0x58, 0xa4, 0xbb, 0xa1,
					0xdc, 0xf2, 0x83, 0x37, 0x42, 0xe4, 0x7a, 0x32, 0x9c, 0xcc, 0xab, 0x4a, 0x8f, 0x6e, 0x04, 0x27,
					0x2e, 0xe7, 0xe2, 0x5a, 0x96, 0x16, 0x23, 0x2b, 0xc2, 0x65, 0x66, 0x0f, 0xbc, 0xa9, 0x47, 0x41,
					0x34, 0x48, 0xfc, 0xb7, 0x6a, 0x88, 0xa5, 0x53, 0x86, 0xf9, 0x5b, 0xdb, 0x38, 0x7b, 0xc3, 0x1e,
					0x22, 0x33, 0x24, 0x28, 0x36, 0xc7, 0xb2, 0x3b, 0x8e, 0x77, 0xba, 0xf5, 0x14, 0x9f, 0x08, 0x55,
					0x9b, 0x4c, 0xfe, 0x60, 0x5c, 0xda, 0x18, 0x46, 0xcd, 0x7d, 0x21, 0xb0, 0x3f, 0x1b, 0x89, 0xff,
					0xeb, 0x84, 0x69, 0x3a, 0x9d, 0xd7, 0xd3, 0x70, 0x67, 0x40, 0xb5, 0xde, 0x5d, 0x30, 0x91, 0xb1,
					0x78, 0x11, 0x01, 0xe5, 0x00, 0x68, 0x98, 0xa0, 0xc5, 0x02, 0xa6, 0x74, 0x2d, 0x0b, 0xa2, 0x76,
					0xb3, 0xbe, 0xce, 0xbd, 0xae, 0xe9, 0x8a, 0x31, 0x1c, 0xec, 0xf1, 0x99, 0x94, 0xaa, 0xf6, 0x26,
					0x2f, 0xef, 0xe8, 0x8c, 0x35, 0x03, 0xd4, 0x7f, 0xfb, 0x05, 0xc1, 0x5e, 0x90, 0x20, 0x3d, 0x82,
					0xf7, 0xea, 0x0a, 0x0d, 0x7e, 0xf8, 0x50, 0x1a, 0xc4, 0x07, 0x57, 0xb8, 0x3c, 0x62, 0xe3, 0xc8,
					0xac, 0x52, 0x64, 0x10, 0xd0, 0xd9, 0x13, 0x0c, 0x12, 0x29, 0x51, 0xb9, 0xcf, 0xd6, 0x73, 0x8d,
					0x81, 0x54, 0xc0, 0xed, 0x4e, 0x44, 0xa7, 0x2a, 0x85, 0x25, 0xe6, 0xca, 0x7c, 0x8b, 0x56, 0x80
				},
				{
					0xce, 0xbb, 0xeb, 0x92, 0xea, 0xcb, 0x13, 0xc1, 0xe9, 0x3a, 0xd6, 0xb2, 0xd2, 0x90, 0x17, 0xf8,
					0x42, 0x15, 0x56, 0xb4, 0x65, 0x1c, 0x88, 0x43, 0xc5, 0x5c, 0x36, 0xba, 0xf5, 0x57, 0x67, 0x8d,
					0x31, 0xf6, 0x64, 0x58, 0x9e, 0xf4, 0x22, 0xaa, 0x75, 0x0f, 0x02, 0xb1, 0xdf, 0x6d, 0x73, 0x4d,
					0x7c, 0x26, 0x2e, 0xf7, 0x08, 0x5d, 0x44, 0x3e, 0x9f, 0x14, 0xc8, 0xae, 0x54, 0x10, 0xd8, 0xbc,
					0x1a, 0x6b, 0x69, 0xf3, 0xbd, 0x33, 0xab, 0xfa, 0xd1, 0x9b, 0x68, 0x4e, 0x16, 0x95, 0x91, 0xee,
					0x4c, 0x63, 0x8e, 0x5b, 0xcc, 0x3c, 0x19, 0xa1, 0x81, 0x49, 0x7b, 0xd9, 0x6f, 0x37, 0x60, 0xca,
					0xe7, 0x2b, 0x48, 0xfd, 0x96, 0x45, 0xfc, 0x41, 0x12, 0x0d, 0x79, 0xe5, 0x89, 0x8c, 0xe3, 0x20,
					0x30, 0xdc, 0xb7, 0x6c, 0x4a, 0xb5, 0x3f, 0x97, 0xd4, 0x62, 0x2d, 0x06, 0xa4, 0xa5, 0x83, 0x5f,
					0x2a, 0xda, 0xc9, 0x00, 0x7e, 0xa2, 0x55, 0xbf, 0x11, 0xd5, 0x9c, 0xcf, 0x0e, 0x0a, 0x3d, 0x51,
					0x7d, 0x93, 0x1b, 0xfe, 0xc4, 0x47, 0x09, 0x86, 0x0b, 0x8f, 0x9d, 0x6a, 0x07, 0xb9, 0xb0, 0x98,
					0x18, 0x32, 0x71, 0x4b, 0xef, 0x3b, 0x70, 0xa0, 0xe4, 0x40, 0xff, 0xc3, 0xa9, 0xe6, 0x78, 0xf9,
					0x8b, 0x46, 0x80, 0x1e, 0x38, 0xe1, 0xb8, 0xa8, 0xe0, 0x0c, 0x23, 0x76, 0x1d, 0x25, 0x24, 0x05,
					0xf1, 0x6e, 0x94, 0x28, 0x9a, 0x84, 0xe8, 0xa3, 0x4f, 0x77, 0xd3, 0x85, 0xe2, 0x52, 0xf2, 0x82,
					0x50, 0x7a, 0x2f, 0x74, 0x53, 0xb3, 0x61, 0xaf, 0x39, 0x35, 0xde, 0xcd, 0x1f, 0x99, 0xac, 0xad,
					0x72, 0x2c, 0xdd, 0xd0, 0x87, 0xbe, 0x5e, 0xa6, 0xec, 0x04, 0xc6, 0x03, 0x34, 0xfb, 0xdb, 0x59,
					0xb6, 0xc2, 0x01, 0xf0, 0x5a, 0xed, 0xa7, 0x66, 0x21, 0x7f, 0x8a, 0x27, 0xc7, 0xc0, 0x29, 0xd7
				},
				{
					0x93, 0xd9, 0x9a, 0xb5, 0x98, 0x22, 0x45, 0xfc, 0xba, 0x6a, 0xdf, 0x02, 0x9f, 0xdc, 0x51, 0x59,
					0x4a, 0x17, 0x2b, 0xc2, 0x94, 0xf4, 0xbb, 0xa3, 0x62, 0xe4, 0x71, 0xd4, 0xcd, 0x70, 0x16, 0xe1,
					0x49, 0x3c, 0xc0, 0xd8, 0x5c, 0x9b, 0xad, 0x85, 0x53, 0xa1, 0x7a, 0xc8, 0x2d, 0xe0, 0xd1, 0x72,
					0xa6, 0x2c, 0xc4, 0xe3, 0x76, 0x78, 0xb7, 0xb4, 0x09, 0x3b, 0x0e, 0x41, 0x4c, 0xde, 0xb2, 0x90,
					0x25, 0xa5, 0xd7, 0x03, 0x11, 0x00, 0xc3, 0x2e, 0x92, 0xef, 0x4e, 0x12, 0x9d, 0x7d, 0xcb, 0x35,
					0x10, 0xd5, 0x4f, 0x9e, 0x4d, 0xa9, 0x55, 0xc6, 0xd0, 0x7b, 0x18, 0x97, 0xd3, 0x36, 0xe6, 0x48,
					0x56, 0x81, 0x8f, 0x77, 0xcc, 0x9c, 0xb9, 0xe2, 0xac, 0xb8, 0x2f, 0x15, 0xa4, 0x7c, 0xda, 0x38,
					0x1e, 0x0b, 0x05, 0xd6, 0x14, 0x6e, 0x6c, 0x7e, 0x66, 0xfd, 0xb1, 0xe5, 0x60, 0xaf, 0x5e, 0x33,
					0x87, 0xc9, 0xf0, 0x5d, 0x6d, 0x3f, 0x88, 0x8d, 0xc7, 0xf7, 0x1d, 0xe9, 0xec, 0xed, 0x80, 0x29,
					0x27, 0xcf, 0x99, 0xa8, 0x50, 0x0f, 0x37, 0x24, 0x28, 0x30, 0x95, 0xd2, 0x3e, 0x5b, 0x40, 0x83,
					0xb3, 0x69, 0x57, 0x1f, 0x07, 0x1c, 0x8a, 0xbc, 0x20, 0xeb, 0xce, 0x8e, 0xab, 0xee, 0x31, 0xa2,
					0x73, 0xf9, 0xca, 0x3a, 0x1a, 0xfb, 0x0d, 0xc1, 0xfe, 0xfa, 0xf2, 0x6f, 0xbd, 0x96, 0xdd, 0x43,
					0x52, 0xb6, 0x08, 0xf3, 0xae, 0xbe, 0x19, 0x89, 0x32, 0x26, 0xb0, 0xea, 0x4b, 0x64, 0x84, 0x82,
					0x6b, 0xf5, 0x79, 0xbf, 0x01, 0x5f, 0x75, 0x63, 0x1b, 0x23, 0x3d, 0x68, 0x2a, 0x65, 0xe8, 0x91,
					0xf6, 0xff, 0x13, 0x58, 0xf1, 0x47, 0x0a, 0x7f, 0xc5, 0xa7, 0xe7, 0x61, 0x5a, 0x06, 0x46, 0x44,
					0x42, 0x04, 0xa0, 0xdb, 0x39, 0x86, 0x54, 0xaa, 0x8c, 0x34, 0x21, 0x8b, 0xf8, 0x0c, 0x74, 0x67
				},
				{
					0x68, 0x8d, 0xca, 0x4d, 0x73, 0x4b, 0x4e, 0x2a, 0xd4, 0x52, 0x26, 0xb3, 0x54, 0x1e, 0x19, 0x1f,
					0x22, 0x03, 0x46, 0x3d, 0x2d, 0x4a, 0x53, 0x83, 0x13, 0x8a, 0xb7, 0xd5, 0x25, 0x79, 0xf5, 0xbd,
					0x58, 0x2f, 0x0d, 0x02, 0xed, 0x51, 0x9e, 0x11, 0xf2, 0x3e, 0x55, 0x5e, 0xd1, 0x16, 0x3c, 0x66,
					0x70, 0x5d, 0xf3, 0x45, 0x40, 0xcc, 0xe8, 0x94, 0x56, 0x08, 0xce, 0x1a, 0x3a, 0xd2, 0xe1, 0xdf,
					0xb5, 0x38, 0x6e, 0x0e, 0xe5, 0xf4, 0xf9, 0x86, 0xe9, 0x4f, 0xd6, 0x85, 0x23, 0xcf, 0x32, 0x99,
					0x31, 0x14, 0xae, 0xee, 0xc8, 0x48, 0xd3, 0x30, 0xa1, 0x92, 0x41, 0xb1, 0x18, 0xc4, 0x2c, 0x71,
					0x72, 0x44, 0x15, 0xfd, 0x37, 0xbe, 0x5f, 0xaa, 0x9b, 0x88, 0xd8, 0xab, 0x89, 0x9c, 0xfa, 0x60,
					0xea, 0xbc, 0x62, 0x0c, 0x24, 0xa6, 0xa8, 0xec, 0x67, 0x20, 0xdb, 0x7c, 0x28, 0xdd, 0xac, 0x5b,
					0x34, 0x7e, 0x10, 0xf1, 0x7b, 0x8f, 0x63, 0xa0, 0x05, 0x9a, 0x43, 0x77, 0x21, 0xbf, 0x27, 0x09,
					0xc3, 0x9f, 0xb6, 0xd7, 0x29, 0xc2, 0xeb, 0xc0, 0xa4, 0x8b, 0x8c, 0x1d, 0xfb, 0xff, 0xc1, 0xb2,
					0x97, 0x2e, 0xf8, 0x65, 0xf6, 0x75, 0x07, 0x04, 0x49, 0x33, 0xe4, 0xd9, 0xb9, 0xd0, 0x42, 0xc7,
					0x6c, 0x90, 0x00, 0x8e, 0x6f, 0x50, 0x01, 0xc5, 0xda, 0x47, 0x3f, 0xcd, 0x69, 0xa2, 0xe2, 0x7a,
					0xa7, 0xc6, 0x93, 0x0f, 0x0a, 0x06, 0xe6, 0x2b, 0x96, 0xa3, 0x1c, 0xaf, 0x6a, 0x12, 0x84, 0x39,
					0xe7, 0xb0, 0x82, 0xf7, 0xfe, 0x9d, 0x87, 0x5c, 0x81, 0x35, 0xde, 0xb4, 0xa5, 0xfc, 0x80, 0xef,
					0xcb, 0xbb, 0x6b, 0x76, 0xba, 0x5a, 0x7d, 0x78, 0x0b, 0x95, 0xe3, 0xad, 0x74, 0x98, 0x3b, 0x36,
					0x64, 0x6d, 0xdc, 0xf0, 0x59, 0xa9, 0x4c, 0x17, 0x7f, 0x91, 0xb8, 0xc9, 0x57, 0x1b, 0xe0, 0x61
				}
			};
			typedef void (*kupyna_sbox_fn)(uint64_t[8]);
			const kupyna_sbox_fn fns[4] = {
				&digestpp::detail::kupyna_functions::ct_kupyna_sbox0,
				&digestpp::detail::kupyna_functions::ct_kupyna_sbox1,
				&digestpp::detail::kupyna_functions::ct_kupyna_sbox2,
				&digestpp::detail::kupyna_functions::ct_kupyna_sbox3
			};
			for (size_t batch = 0; batch < 4; ++batch)
			{
				uint64_t orig[8] = {};
				for (size_t w = 0; w < 8; ++w)
				{
					uint64_t v = 0;
					for (size_t b = 0; b < 8; ++b)
						v |= static_cast<uint64_t>(batch * 64 + w * 8 + b) << (8 * b);
					orig[w] = v;
				}
				for (size_t s = 0; s < 4; ++s)
				{
					uint64_t words[8];
					memcpy(words, orig, sizeof(words));
					digestpp::detail::to_bitplanes_64(words);
					fns[s](words);
					digestpp::detail::from_bitplanes_64(words);
					for (size_t w = 0; w < 8; ++w)
					{
						for (size_t b = 0; b < 8; ++b)
						{
							const size_t idx = batch * 64 + w * 8 + b;
							const unsigned char actual = static_cast<unsigned char>((words[w] >> (8 * b)) & 0xffu);
							if (actual != kupyna_sbox[s][idx])
							{
								std::cerr << "ct_kupyna_sbox" << s << " mismatch at index " << idx << std::endl;
								errors++;
							}
						}
					}
				}
			}

			// Kupyna CT Kogge-Stone ct_add_const_q_bs carry-propagation edge cases (R=8 and R=16)
			const uint64_t edge_cols[8] = {
				0x0000000000000000ull,
				0xffffffffffffffffull,
				0x000f0f0f0f0f0f0dull, // ripples carry across all 8 bytes
				0x000f0f0f0f0f0f0cull, // just below full carry ripple
				0x8000000000000000ull,
				0x7fffffffffffffffull,
				0x0123456789abcdefull,
				0xfedcba9876543210ull
			};
			for (int mode = 0; mode < 3; ++mode)
			{
				const int R = (mode == 0) ? 8 : 16;
				const int col_off = (mode == 2) ? 8 : 0;
				const bool high_bit7 = (mode == 1);
				const uint64_t rounds = (R == 16) ? 14 : 10;
				for (uint64_t r = 0; r < rounds; ++r)
				{
					uint64_t got[8];
					memcpy(got, edge_cols, sizeof(got));
					digestpp::detail::to_bitplanes_64(got);
					digestpp::detail::kupyna_functions::ct_add_const_q_bs(got, r, high_bit7);
					digestpp::detail::from_bitplanes_64(got);
					for (int c = 0; c < 8; ++c)
					{
						const int j = col_off + c;
						const uint64_t expected = edge_cols[c]
							+ (0x00F0F0F0F0F0F0F3ull ^ ((static_cast<uint64_t>(((R - 1 - j) * 0x10) ^ static_cast<unsigned char>(r))) << 56));
						if (got[c] != expected)
						{
							std::cerr << "ct_add_const_q_bs mismatch mode=" << mode << " r=" << r << " c=" << c << std::endl;
							errors++;
						}
					}
				}
			}

			// Exhaustive 256-entry verification of bitsliced Streebog S-box pi (RFC 6986)
			static const unsigned char streebog_pi[256] = {
				0xfc, 0xee, 0xdd, 0x11, 0xcf, 0x6e, 0x31, 0x16, 0xfb, 0xc4, 0xfa, 0xda, 0x23, 0xc5, 0x04, 0x4d,
				0xe9, 0x77, 0xf0, 0xdb, 0x93, 0x2e, 0x99, 0xba, 0x17, 0x36, 0xf1, 0xbb, 0x14, 0xcd, 0x5f, 0xc1,
				0xf9, 0x18, 0x65, 0x5a, 0xe2, 0x5c, 0xef, 0x21, 0x81, 0x1c, 0x3c, 0x42, 0x8b, 0x01, 0x8e, 0x4f,
				0x05, 0x84, 0x02, 0xae, 0xe3, 0x6a, 0x8f, 0xa0, 0x06, 0x0b, 0xed, 0x98, 0x7f, 0xd4, 0xd3, 0x1f,
				0xeb, 0x34, 0x2c, 0x51, 0xea, 0xc8, 0x48, 0xab, 0xf2, 0x2a, 0x68, 0xa2, 0xfd, 0x3a, 0xce, 0xcc,
				0xb5, 0x70, 0x0e, 0x56, 0x08, 0x0c, 0x76, 0x12, 0xbf, 0x72, 0x13, 0x47, 0x9c, 0xb7, 0x5d, 0x87,
				0x15, 0xa1, 0x96, 0x29, 0x10, 0x7b, 0x9a, 0xc7, 0xf3, 0x91, 0x78, 0x6f, 0x9d, 0x9e, 0xb2, 0xb1,
				0x32, 0x75, 0x19, 0x3d, 0xff, 0x35, 0x8a, 0x7e, 0x6d, 0x54, 0xc6, 0x80, 0xc3, 0xbd, 0x0d, 0x57,
				0xdf, 0xf5, 0x24, 0xa9, 0x3e, 0xa8, 0x43, 0xc9, 0xd7, 0x79, 0xd6, 0xf6, 0x7c, 0x22, 0xb9, 0x03,
				0xe0, 0x0f, 0xec, 0xde, 0x7a, 0x94, 0xb0, 0xbc, 0xdc, 0xe8, 0x28, 0x50, 0x4e, 0x33, 0x0a, 0x4a,
				0xa7, 0x97, 0x60, 0x73, 0x1e, 0x00, 0x62, 0x44, 0x1a, 0xb8, 0x38, 0x82, 0x64, 0x9f, 0x26, 0x41,
				0xad, 0x45, 0x46, 0x92, 0x27, 0x5e, 0x55, 0x2f, 0x8c, 0xa3, 0xa5, 0x7d, 0x69, 0xd5, 0x95, 0x3b,
				0x07, 0x58, 0xb3, 0x40, 0x86, 0xac, 0x1d, 0xf7, 0x30, 0x37, 0x6b, 0xe4, 0x88, 0xd9, 0xe7, 0x89,
				0xe1, 0x1b, 0x83, 0x49, 0x4c, 0x3f, 0xf8, 0xfe, 0x8d, 0x53, 0xaa, 0x90, 0xca, 0xd8, 0x85, 0x61,
				0x20, 0x71, 0x67, 0xa4, 0x2d, 0x2b, 0x09, 0x5b, 0xcb, 0x9b, 0x25, 0xd0, 0xbe, 0xe5, 0x6c, 0x52,
				0x59, 0xa6, 0x74, 0xd2, 0xe6, 0xf4, 0xb4, 0xc0, 0xd1, 0x66, 0xaf, 0xc2, 0x39, 0x4b, 0x63, 0xb6
			};
			for (size_t batch = 0; batch < 4; ++batch)
			{
				uint64_t words[8] = {};
				for (size_t w = 0; w < 8; ++w)
				{
					uint64_t v = 0;
					for (size_t b = 0; b < 8; ++b)
						v |= static_cast<uint64_t>(batch * 64 + w * 8 + b) << (8 * b);
					words[w] = v;
				}
				digestpp::detail::to_bitplanes_64(words);
				digestpp::detail::streebog_functions::streebog_pi_bs(words);
				digestpp::detail::from_bitplanes_64(words);
				for (size_t w = 0; w < 8; ++w)
				{
					for (size_t b = 0; b < 8; ++b)
					{
						const size_t idx = batch * 64 + w * 8 + b;
						const unsigned char actual = static_cast<unsigned char>((words[w] >> (8 * b)) & 0xffu);
						if (actual != streebog_pi[idx])
						{
							std::cerr << "streebog_pi_bs mismatch at index " << idx << std::endl;
							errors++;
						}
					}
				}
			}

			// Branchless Streebog addm 512-bit carry-propagation edge cases
			struct addm_case { uint64_t h[8]; uint64_t m[8]; };
			const addm_case addm_cases[] = {
				// Full 512-bit wraparound: 0xffff...ffff + 1 == 0
				{ { 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull,
				    0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull },
				  { 1ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull } },
				// Carry out on every limb simultaneously (0xffff... + 0xffff...)
				{ { 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull,
				    0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull },
				  { 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull,
				    0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull, 0xffffffffffffffffull } },
				// MSB boundary (0x7fff... + 1, 0x8000... + 0x8000...)
				{ { 0x7fffffffffffffffull, 0x8000000000000000ull, 0xffffffffffffffffull, 0x7fffffffffffffffull,
				    0x8000000000000000ull, 0x0000000000000000ull, 0xfffffffffffffffeull, 0x0000000000000001ull },
				  { 0x0000000000000001ull, 0x8000000000000000ull, 0x0000000000000000ull, 0x8000000000000000ull,
				    0x7fffffffffffffffull, 0xffffffffffffffffull, 0x0000000000000001ull, 0xfffffffffffffffeull } },
				// Carry ripple stopping at each limb
				{ { 0xffffffffffffffffull, 0xffffffffffffffffull, 0xfffffffffffffffeull, 0xffffffffffffffffull,
				    0x0000000000000000ull, 0xffffffffffffffffull, 0xffffffffffffffffull, 0x7fffffffffffffffull },
				  { 0x0000000000000001ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000001ull,
				    0xffffffffffffffffull, 0x0000000000000000ull, 0x0000000000000000ull, 0x8000000000000000ull } }
			};
			for (size_t ci = 0; ci < sizeof(addm_cases) / sizeof(addm_cases[0]); ++ci)
			{
				uint64_t got[8];
				uint64_t ref[8];
				unsigned char mb[64];
				memcpy(got, addm_cases[ci].h, sizeof(got));
				memcpy(ref, addm_cases[ci].h, sizeof(ref));
				digestpp::detail::store_le_bytes(mb, addm_cases[ci].m, 0, 64);
				digestpp::detail::streebog_functions::addm(mb, got);
				uint64_t carry = 0;
				for (int i = 0; i < 8; ++i)
				{
					const uint64_t t = ref[i] + addm_cases[ci].m[i];
					const bool ov = t < ref[i];
					const uint64_t s = t + carry;
					carry = (ov || s < t) ? 1ull : 0ull;
					ref[i] = s;
					if (got[i] != ref[i])
					{
						std::cerr << "streebog addm mismatch case=" << ci << " limb=" << i << std::endl;
						errors++;
					}
				}
			}
		}
#endif
	}

	std::cout << "Self-test completed with " << errors << " errors." << std::endl;
	return errors;
}

int main()
{
	int errors = 0;
	std::cout << "Now doing example-test..." << std::endl;
	errors += test_examples();
	std::cout << "Now doing self-test, this can take a while..." << std::endl;
	errors += basic_self_test();
	return std::min(errors, 255);
}

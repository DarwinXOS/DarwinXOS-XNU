/* DARWINX - TEST ONLY. NOT SECURE. Never ship this.
 * Stand-ins for what corecrypto normally provides. There is no real
 * encryption or hashing, and the random numbers are predictable. */
#include <kern/startup.h>
#include <libkern/crypto/register_crypto.h>
#include <kern/clock.h>

static int
hr_test_stub(void)
{
	return 0;
}

/* XNU loops until it gets non-zero random numbers, so give it some (not secure) */
static void
hr_test_generate(struct cckprng_ctx *ctx __unused, unsigned gen_idx __unused, size_t nbytes, void *out)
{
	static uint64_t state = 0x9e3779b97f4a7c15ULL;
	uint8_t *p = out;

	state ^= mach_absolute_time();
	for (size_t i = 0; i < nbytes; i++) {
		state ^= state << 13;
		state ^= state >> 7;
		state ^= state << 17;
		p[i] = (uint8_t)(state >> 32);
	}
}

static void *hr_test_crypto[sizeof(struct crypto_functions) / sizeof(void *)];

/* Some table entries are small data records (sizes), followed by functions */
#define HR_WORDS 16
static uintptr_t hr_md5[HR_WORDS], hr_sha1[HR_WORDS], hr_sha256[HR_WORDS], hr_sha384[HR_WORDS], hr_sha512[HR_WORDS], hr_block[HR_WORDS], hr_stream[HR_WORDS], hr_gcm[HR_WORDS];

static void
hr_test_record(uintptr_t *r, uintptr_t a, uintptr_t b, uintptr_t c, size_t used)
{
	uintptr_t head[3] = { a, b, c };

	for (size_t i = 0; i < HR_WORDS; i++) {
		r[i] = i < used ? head[i] : (uintptr_t)hr_test_stub;
	}
}

static void
hr_test_crypto_init(void)
{
	void **prng = (void **)(uintptr_t)&prng_funcs;
	struct crypto_functions *t = (struct crypto_functions *)(uintptr_t)hr_test_crypto;

	for (size_t i = 0; i < sizeof(hr_test_crypto) / sizeof(void *); i++) {
		hr_test_crypto[i] = (void *)(uintptr_t)hr_test_stub;
	}

	/* digests: output, state, block sizes (must be the real ones, XNU copies that many bytes), then three empty fields */
	hr_test_record(hr_md5, 16, 16, 64, 3);
	hr_md5[3] = hr_md5[4] = hr_md5[5] = 0;
	hr_test_record(hr_sha1, 20, 20, 64, 3);
	hr_sha1[3] = hr_sha1[4] = hr_sha1[5] = 0;
	hr_test_record(hr_sha256, 32, 32, 64, 3);
	hr_sha256[3] = hr_sha256[4] = hr_sha256[5] = 0;
	hr_test_record(hr_sha384, 48, 64, 128, 3);
	hr_sha384[3] = hr_sha384[4] = hr_sha384[5] = 0;
	hr_test_record(hr_sha512, 64, 64, 128, 3);
	hr_sha512[3] = hr_sha512[4] = hr_sha512[5] = 0;
	/* ECB/CBC: context size, block size.  CTR/XTS: one more size.  GCM: size, mode, block size */
	hr_test_record(hr_block, 16, 16, 0, 2);
	hr_test_record(hr_stream, 16, 16, 16, 3);
	hr_test_record(hr_gcm, 16, 0, 16, 3);

#define HR_SET(field, record) t->field = (const void *)(record)
	HR_SET(ccmd5_di, hr_md5);
	HR_SET(ccsha1_di, hr_sha1);
	HR_SET(ccsha256_di, hr_sha256);
	HR_SET(ccsha384_di, hr_sha384);
	HR_SET(ccsha512_di, hr_sha512);
	HR_SET(ccaes_ecb_encrypt, hr_block);
	HR_SET(ccaes_ecb_decrypt, hr_block);
	HR_SET(ccaes_cbc_encrypt, hr_block);
	HR_SET(ccaes_cbc_decrypt, hr_block);
	HR_SET(ccaes_ctr_crypt, hr_stream);
	HR_SET(ccaes_xts_encrypt, hr_stream);
	HR_SET(ccaes_xts_decrypt, hr_stream);
	HR_SET(ccaes_gcm_encrypt, hr_gcm);
	HR_SET(ccaes_gcm_decrypt, hr_gcm);
	HR_SET(ccdes_ecb_encrypt, hr_block);
	HR_SET(ccdes_ecb_decrypt, hr_block);
	HR_SET(ccdes_cbc_encrypt, hr_block);
	HR_SET(ccdes_cbc_decrypt, hr_block);
	HR_SET(cctdes_ecb_encrypt, hr_block);
	HR_SET(cctdes_ecb_decrypt, hr_block);
	HR_SET(cctdes_cbc_encrypt, hr_block);
	HR_SET(cctdes_cbc_decrypt, hr_block);
	register_crypto_functions((crypto_functions_t)(uintptr_t)hr_test_crypto);

	for (size_t i = 0; i < sizeof(prng_funcs) / sizeof(void *); i++) {
		prng[i] = (void *)(uintptr_t)hr_test_stub;
	}
	prng_funcs.generate = hr_test_generate;
	prng_ready = 1;
	printf("DARWINX: TEST crypto stubs in use (NOT SECURE)\n");
}
STARTUP(EARLY_BOOT, STARTUP_RANK_FIRST, hr_test_crypto_init);

#include "golem_pch.hpp"

namespace Hector
{
   GMD5::GMD5()
   {
   }

   GMD5::~GMD5()
   {
   }

   void GMD5::Init(GMD5_CTX* ctx)
   {
      ctx->buf[0] = 0x67452301;
      ctx->buf[1] = 0xefcdab89;
      ctx->buf[2] = 0x98badcfe;
      ctx->buf[3] = 0x10325476;
      ctx->bits[0] = 0;
      ctx->bits[1] = 0;
   }

#define MD5_CHOOSE(x, y, z) ((z) ^ ((x) & ((y) ^ (z))))
#define MD5_PARITY(x, y, z) ((x) ^ (y) ^ (z))
#define MD5_MIX(x, y, z) ((y) ^ ((x) | ~(z)))

#define MD5_STEP(word, next, mix, input, shift) \
   do { \
      (word) += (mix) + (input); \
      (word) = ((word) << (shift)) | ((word) >> (32 - (shift))); \
      (word) += (next); \
   } while (0)

   void GMD5::Transform(UINT32 buf[4], UINT32 in[16])
   {
      UINT32 a = buf[0], b = buf[1], c = buf[2], d = buf[3];

      MD5_STEP(a, b, MD5_CHOOSE(b, c, d), in[0] + 0xd76aa478, 7);
      MD5_STEP(d, a, MD5_CHOOSE(a, b, c), in[1] + 0xe8c7b756, 12);
      MD5_STEP(c, d, MD5_CHOOSE(d, a, b), in[2] + 0x242070db, 17);
      MD5_STEP(b, c, MD5_CHOOSE(c, d, a), in[3] + 0xc1bdceee, 22);
      MD5_STEP(a, b, MD5_CHOOSE(b, c, d), in[4] + 0xf57c0faf, 7);
      MD5_STEP(d, a, MD5_CHOOSE(a, b, c), in[5] + 0x4787c62a, 12);
      MD5_STEP(c, d, MD5_CHOOSE(d, a, b), in[6] + 0xa8304613, 17);
      MD5_STEP(b, c, MD5_CHOOSE(c, d, a), in[7] + 0xfd469501, 22);
      MD5_STEP(a, b, MD5_CHOOSE(b, c, d), in[8] + 0x698098d8, 7);
      MD5_STEP(d, a, MD5_CHOOSE(a, b, c), in[9] + 0x8b44f7af, 12);
      MD5_STEP(c, d, MD5_CHOOSE(d, a, b), in[10] + 0xffff5bb1, 17);
      MD5_STEP(b, c, MD5_CHOOSE(c, d, a), in[11] + 0x895cd7be, 22);
      MD5_STEP(a, b, MD5_CHOOSE(b, c, d), in[12] + 0x6b901122, 7);
      MD5_STEP(d, a, MD5_CHOOSE(a, b, c), in[13] + 0xfd987193, 12);
      MD5_STEP(c, d, MD5_CHOOSE(d, a, b), in[14] + 0xa679438e, 17);
      MD5_STEP(b, c, MD5_CHOOSE(c, d, a), in[15] + 0x49b40821, 22);

      MD5_STEP(a, b, MD5_CHOOSE(d, b, c), in[1] + 0xf61e2562, 5);
      MD5_STEP(d, a, MD5_CHOOSE(c, a, b), in[6] + 0xc040b340, 9);
      MD5_STEP(c, d, MD5_CHOOSE(b, d, a), in[11] + 0x265e5a51, 14);
      MD5_STEP(b, c, MD5_CHOOSE(a, c, d), in[0] + 0xe9b6c7aa, 20);
      MD5_STEP(a, b, MD5_CHOOSE(d, b, c), in[5] + 0xd62f105d, 5);
      MD5_STEP(d, a, MD5_CHOOSE(c, a, b), in[10] + 0x02441453, 9);
      MD5_STEP(c, d, MD5_CHOOSE(b, d, a), in[15] + 0xd8a1e681, 14);
      MD5_STEP(b, c, MD5_CHOOSE(a, c, d), in[4] + 0xe7d3fbc8, 20);
      MD5_STEP(a, b, MD5_CHOOSE(d, b, c), in[9] + 0x21e1cde6, 5);
      MD5_STEP(d, a, MD5_CHOOSE(c, a, b), in[14] + 0xc33707d6, 9);
      MD5_STEP(c, d, MD5_CHOOSE(b, d, a), in[3] + 0xf4d50d87, 14);
      MD5_STEP(b, c, MD5_CHOOSE(a, c, d), in[8] + 0x455a14ed, 20);
      MD5_STEP(a, b, MD5_CHOOSE(d, b, c), in[13] + 0xa9e3e905, 5);
      MD5_STEP(d, a, MD5_CHOOSE(c, a, b), in[2] + 0xfcefa3f8, 9);
      MD5_STEP(c, d, MD5_CHOOSE(b, d, a), in[7] + 0x676f02d9, 14);
      MD5_STEP(b, c, MD5_CHOOSE(a, c, d), in[12] + 0x8d2a4c8a, 20);

      MD5_STEP(a, b, MD5_PARITY(b, c, d), in[5] + 0xfffa3942, 4);
      MD5_STEP(d, a, MD5_PARITY(a, b, c), in[8] + 0x8771f681, 11);
      MD5_STEP(c, d, MD5_PARITY(d, a, b), in[11] + 0x6d9d6122, 16);
      MD5_STEP(b, c, MD5_PARITY(c, d, a), in[14] + 0xfde5380c, 23);
      MD5_STEP(a, b, MD5_PARITY(b, c, d), in[1] + 0xa4beea44, 4);
      MD5_STEP(d, a, MD5_PARITY(a, b, c), in[4] + 0x4bdecfa9, 11);
      MD5_STEP(c, d, MD5_PARITY(d, a, b), in[7] + 0xf6bb4b60, 16);
      MD5_STEP(b, c, MD5_PARITY(c, d, a), in[10] + 0xbebfbc70, 23);
      MD5_STEP(a, b, MD5_PARITY(b, c, d), in[13] + 0x289b7ec6, 4);
      MD5_STEP(d, a, MD5_PARITY(a, b, c), in[0] + 0xeaa127fa, 11);
      MD5_STEP(c, d, MD5_PARITY(d, a, b), in[3] + 0xd4ef3085, 16);
      MD5_STEP(b, c, MD5_PARITY(c, d, a), in[6] + 0x04881d05, 23);
      MD5_STEP(a, b, MD5_PARITY(b, c, d), in[9] + 0xd9d4d039, 4);
      MD5_STEP(d, a, MD5_PARITY(a, b, c), in[12] + 0xe6db99e5, 11);
      MD5_STEP(c, d, MD5_PARITY(d, a, b), in[15] + 0x1fa27cf8, 16);
      MD5_STEP(b, c, MD5_PARITY(c, d, a), in[2] + 0xc4ac5665, 23);

      MD5_STEP(a, b, MD5_MIX(b, c, d), in[0] + 0xf4292244, 6);
      MD5_STEP(d, a, MD5_MIX(a, b, c), in[7] + 0x432aff97, 10);
      MD5_STEP(c, d, MD5_MIX(d, a, b), in[14] + 0xab9423a7, 15);
      MD5_STEP(b, c, MD5_MIX(c, d, a), in[5] + 0xfc93a039, 21);
      MD5_STEP(a, b, MD5_MIX(b, c, d), in[12] + 0x655b59c3, 6);
      MD5_STEP(d, a, MD5_MIX(a, b, c), in[3] + 0x8f0ccc92, 10);
      MD5_STEP(c, d, MD5_MIX(d, a, b), in[10] + 0xffeff47d, 15);
      MD5_STEP(b, c, MD5_MIX(c, d, a), in[1] + 0x85845dd1, 21);
      MD5_STEP(a, b, MD5_MIX(b, c, d), in[8] + 0x6fa87e4f, 6);
      MD5_STEP(d, a, MD5_MIX(a, b, c), in[15] + 0xfe2ce6e0, 10);
      MD5_STEP(c, d, MD5_MIX(d, a, b), in[6] + 0xa3014314, 15);
      MD5_STEP(b, c, MD5_MIX(c, d, a), in[13] + 0x4e0811a1, 21);
      MD5_STEP(a, b, MD5_MIX(b, c, d), in[4] + 0xf7537e82, 6);
      MD5_STEP(d, a, MD5_MIX(a, b, c), in[11] + 0xbd3af235, 10);
      MD5_STEP(c, d, MD5_MIX(d, a, b), in[2] + 0x2ad7d2bb, 15);
      MD5_STEP(b, c, MD5_MIX(c, d, a), in[9] + 0xeb86d391, 21);

      buf[0] += a;
      buf[1] += b;
      buf[2] += c;
      buf[3] += d;
   }

#undef MD5_STEP
#undef MD5_CHOOSE
#undef MD5_PARITY
#undef MD5_MIX

   void GMD5::Update(GMD5_CTX* ctx, unsigned char* buf, unsigned len)
   {
      UINT32 previous = ctx->bits[0];
      ctx->bits[0] += len << 3;
      if (ctx->bits[0] < previous)
         ++ctx->bits[1];
      ctx->bits[1] += len >> 29;

      unsigned used = (previous >> 3) & 63;
      if (used)
      {
         unsigned char* dest = ctx->in1 + used;
         unsigned available = 64 - used;
         if (len < available)
         {
            memcpy(dest, buf, len);
            return;
         }
         memcpy(dest, buf, available);
         Transform(ctx->buf, reinterpret_cast<UINT32*>(ctx->in1));
         buf += available;
         len -= available;
      }

      while (len >= 64)
      {
         memcpy(ctx->in1, buf, 64);
         Transform(ctx->buf, reinterpret_cast<UINT32*>(ctx->in1));
         buf += 64;
         len -= 64;
      }
      memcpy(ctx->in1, buf, len);
   }

   void GMD5::Finalize(unsigned char digest[16], GMD5_CTX* ctx)
   {
      unsigned used = (ctx->bits[0] >> 3) & 63;
      unsigned char* padding = ctx->in1 + used;
      *padding++ = 0x80;
      unsigned remaining = 63 - used;
      if (remaining < 8)
      {
         memset(padding, 0, remaining);
         Transform(ctx->buf, reinterpret_cast<UINT32*>(ctx->in1));
         memset(ctx->in1, 0, 56);
      }
      else
         memset(padding, 0, remaining - 8);

      reinterpret_cast<UINT32*>(ctx->in1)[14] = ctx->bits[0];
      reinterpret_cast<UINT32*>(ctx->in1)[15] = ctx->bits[1];
      Transform(ctx->buf, reinterpret_cast<UINT32*>(ctx->in1));
      memcpy(digest, ctx->buf, 16);
      ctx->buf[0] = 0;
   }

   void GMD5::GenerateSignature(void* in_pSource, UINT32 in_iSize, GMD5Signature* out_pSignature)
   {
      GMD5 md5;
      GMD5_CTX context;
      md5.Init(&context);
      md5.Update(&context, static_cast<unsigned char*>(in_pSource), in_iSize);
      md5.Finalize(out_pSignature->m_iElements, &context);
   }

   bool GMD5::CompareSignatures(const GMD5Signature& in_Sign1, const GMD5Signature& in_Sign2) const
   {
      return Memory::Compare(&in_Sign1, &in_Sign2, 1) == 0;
   }

   char* GMD5::Generate_Signature(void* source, UINT32 size)
   {
      GMD5Signature signature;
      GenerateSignature(source, size, &signature);
      char* text = new char[33];
      for (int i = 0; i < 16; ++i)
         sprintf(text + 2 * i, "%02x", signature.m_iElements[i]);
      return text;
   }

   bool GMD5::Compare_Signature(char* sig1, char* sig2)
   {
      if (strcmp(sig1, sig2))
         return false;
      return true;
   }

   GString GMD5::SignatureToText(const GMD5Signature& in_Signature)
   {
      char text[33];
      for (UINT32 i = 0; i < sizeof(in_Signature.m_iElements); ++i)
         sprintf(text + 2 * i, "%02x", in_Signature.m_iElements[i]);
      return GString(text);
   }
}

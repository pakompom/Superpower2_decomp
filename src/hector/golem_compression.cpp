#include "golem_pch.hpp"

namespace Hector
{
   GSPtrUINT8 GDataCompressor::Compress(const UINT8* in_pSource, INT32 in_iSourceSize,
                                      INT32& out_iCompressedDataSize)
   {
      uLongf l_iSize = static_cast<uLongf>(in_iSourceSize * 1.01) + 12;
      GSPtrUINT8 l_Buffer(new UINT8[l_iSize]);
      const int l_iResult = compress(l_Buffer.get(), &l_iSize, in_pSource,
                                     static_cast<uLong>(in_iSourceSize));
      out_iCompressedDataSize = static_cast<INT32>(l_iSize);
      if(l_iResult != Z_OK)
      {
         // The native failure path resets the zlib length after copying it to the caller.
         l_iSize = 0;
         return GSPtrUINT8();
      }
      return l_Buffer;
   }

   GSPtrUINT8 GDataCompressor::Uncompress(const UINT8* in_pSource, INT32 in_iSourceSize,
                                        INT32& out_iUncompressedDataSize)
   {
      GSPtrUINT8 l_Buffer(new UINT8[out_iUncompressedDataSize]);
      uLongf l_iSize = static_cast<uLongf>(out_iUncompressedDataSize);
      if(uncompress(l_Buffer.get(), &l_iSize, in_pSource, static_cast<uLong>(in_iSourceSize)) != Z_OK)
      {
         out_iUncompressedDataSize = 0;
         return GSPtrUINT8();
      }
      out_iUncompressedDataSize = static_cast<INT32>(l_iSize);
      return l_Buffer;
   }
}

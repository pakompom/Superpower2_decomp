#ifndef _JOSHUA_MOD_INFO_H_
#define _JOSHUA_MOD_INFO_H_

#include "golem_mod.h"

class GModInfo
{
public:
   GModInfo();
   ~GModInfo();

   INT32 Read(const GString& in_sPath);
   const SDK::GMod& Mod() const;
   const GMD5Signature& Signature() const;

private:
   typedef std::map<GString, UINT32> GModFileMap;

   INT32 ReadMetadata(const GString& in_sPath, SDK::GMod& out_Mod);
   void CollectModFiles(const GString& in_sPattern, GModFileMap& out_Files);
   void ComputeSignature(const GString& in_sPath);

   SDK::GMod m_Mod;
   GMD5Signature m_Signature;
   GMD5 m_MD5;
   bool m_bValid;
};

#endif

// [PROD-REM]
// Copyright 2023 WorldBLD. All rights reserved. 

#include "Misc/IEngineCrypto.h"

namespace ExtOpenSSL
{
THIRD_PARTY_INCLUDES_START
#include <openssl/bn.h>
#include <openssl/obj_mac.h>
#include <openssl/opensslv.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/sha.h>
#include <openssl/pem.h>
#include <openssl/err.h>
THIRD_PARTY_INCLUDES_END
}

namespace CityBLD
{
	FRSAKeyHandle GetPrivateKey_RSA(const FStringView PemSource)
	{
		auto ConvertedSource = StringCast<UTF8CHAR>(PemSource.GetData());

		ExtOpenSSL::BIO* KeyBuf = ExtOpenSSL::BIO_new_mem_buf(ConvertedSource.Get(), ConvertedSource.Length());
		ExtOpenSSL::RSA* Key = ExtOpenSSL::PEM_read_bio_RSAPrivateKey(KeyBuf, 0, 0, 0);

		ExtOpenSSL::BIO_free(KeyBuf);

		return Key;
	}
}

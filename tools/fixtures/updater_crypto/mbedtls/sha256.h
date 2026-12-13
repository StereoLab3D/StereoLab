/* Desktop-only compatibility shim for testing the device crypto call sites. */
#ifndef SL_TEST_SHA256_H
#define SL_TEST_SHA256_H
#include <openssl/evp.h>
#include <openssl/sha.h>
typedef struct {EVP_MD_CTX *ctx;} mbedtls_sha256_context;
static inline int mbedtls_sha256_ret(const unsigned char*p,size_t n,unsigned char*h,int mode){return mode||!SHA256(p,n,h);}
static inline void mbedtls_sha256_init(mbedtls_sha256_context*c){c->ctx=EVP_MD_CTX_new();}
static inline int mbedtls_sha256_starts_ret(mbedtls_sha256_context*c,int mode){return mode||!c->ctx||EVP_DigestInit_ex(c->ctx,EVP_sha256(),NULL)!=1;}
static inline int mbedtls_sha256_update_ret(mbedtls_sha256_context*c,const unsigned char*p,size_t n){return EVP_DigestUpdate(c->ctx,p,n)!=1;}
static inline int mbedtls_sha256_finish_ret(mbedtls_sha256_context*c,unsigned char*h){unsigned n=0;return EVP_DigestFinal_ex(c->ctx,h,&n)!=1||n!=32;}
static inline void mbedtls_sha256_free(mbedtls_sha256_context*c){EVP_MD_CTX_free(c->ctx);c->ctx=NULL;}
#endif

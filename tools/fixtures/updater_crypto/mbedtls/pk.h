/* Desktop-only compatibility shim, RSA PKCS#1 v1.5 SHA-256 verification. */
#ifndef SL_TEST_PK_H
#define SL_TEST_PK_H
#include <openssl/pem.h>
#include <openssl/rsa.h>
typedef struct {EVP_PKEY *key;} mbedtls_pk_context;
#define MBEDTLS_PK_RSA 1
#define MBEDTLS_MD_SHA256 1
static inline void mbedtls_pk_init(mbedtls_pk_context*p){p->key=NULL;}
static inline int mbedtls_pk_parse_public_key(mbedtls_pk_context*p,const unsigned char*d,size_t n){BIO*b=BIO_new_mem_buf(d,(int)n);if(!b)return 1;p->key=PEM_read_bio_PUBKEY(b,NULL,NULL,NULL);BIO_free(b);return !p->key;}
static inline int mbedtls_pk_can_do(const mbedtls_pk_context*p,int type){return type==MBEDTLS_PK_RSA&&p->key&&EVP_PKEY_base_id(p->key)==EVP_PKEY_RSA;}
static inline size_t mbedtls_pk_get_bitlen(const mbedtls_pk_context*p){return (size_t)EVP_PKEY_bits(p->key);}
static inline int mbedtls_pk_verify(mbedtls_pk_context*p,int mode,const unsigned char*hash,size_t n,const unsigned char*sig,size_t sigN){EVP_PKEY_CTX*c=EVP_PKEY_CTX_new(p->key,NULL);if(!c)return 1;int ok=mode==MBEDTLS_MD_SHA256&&EVP_PKEY_verify_init(c)>0&&EVP_PKEY_CTX_set_rsa_padding(c,RSA_PKCS1_PADDING)>0&&EVP_PKEY_CTX_set_signature_md(c,EVP_sha256())>0&&EVP_PKEY_verify(c,sig,sigN,hash,n)==1;EVP_PKEY_CTX_free(c);return !ok;}
static inline void mbedtls_pk_free(mbedtls_pk_context*p){EVP_PKEY_free(p->key);p->key=NULL;}
#endif

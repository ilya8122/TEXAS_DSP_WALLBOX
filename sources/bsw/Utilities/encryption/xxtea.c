/**
  ******************************************************************************
  * @file    xxtea.c
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    05-Jun-2017
  * @brief   Chypher block XXTEA components.
  ******************************************************************************
  */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
//#include "BswCommon.h"
#include "xxtea.h"

/***************************************
 * Defines and Typedefs section
 ***************************************/

#define MX (z>>5^y<<2) + (y>>3^z<<4)^(sum^y) + (k[p&3^e]^z);


/************************
 * Interface Functions
 ************************/

/// Encrypt a data buffer using the XXTEA algorithm.
/// \param int32_t* v : pointer to the data buffer to encrypt.
/// \param int32_t n : number of 32-bits words (must be n>=2).
/// \param int32_t* k : encryption key (4 * 32-bits words).
/// \return Always 0.
///
/// The size of the buffer must be a multiple of 4 bytes.
int32_t btea_encrypt(int32_t* v, int32_t n, int32_t* k)
{
	uint32_t z;
    uint32_t y = v[0];
    uint32_t sum = 0;
    uint32_t e;
    uint32_t DELTA = 0x9e3779b9;
	int32_t p, q;
    
    if (n==0) {
        return 0;
    }
    
    z = v[n - 1];

    q = 6 + 52 / n;
    while (q-- > 0) 
    {
        sum += DELTA;
        e = (sum >> 2) & 3;
        for (p = 0; p < n - 1; p++) {
            y = v[p + 1], z = v[p] += MX;
        }
        y = v[0];
        z = v[n - 1] += MX;
    }
    return 0;
}  

/// Same as btea_encrypt(), but used to encrypt one single 32 bits word.
int32_t btea_encrypt_word(int32_t v, int32_t* k)
{
	int32_t v2[2];
	
	// Duplicate the word 'v', because XXTEA expects at least n=2.
	v2[0] = v;
	v2[1] = v;
	
	btea_encrypt(v2, 2, k);
	
	return(v2[0]);
}

/// Decrypt a data buffer using the XXTEA algorithm.
/// \param int32_t* v : pointer to the data buffer to decrypt.
/// \param int32_t n : number of 32-bits words (must be n>=2).
/// \param int32_t* k : encryption key (4 * 32-bits words).
/// \return Always 0.
///
/// The size of the buffer must be a multiple of 4 bytes.
int32_t btea_decrypt(int32_t* v, int32_t n, int32_t* k)
{
	uint32_t z;
    uint32_t y = v[0];
    uint32_t sum = 0;
    uint32_t e;
    uint32_t DELTA = 0x9e3779b9;
	int32_t p, q;
    
    if (n==0) {
        return 0;
    }
    
    z = v[n - 1];

    q = 6 + 52 / n;
    sum = q * DELTA;
    while (sum != 0) 
    {
        e = (sum >> 2) & 3;
        for (p = n - 1; p > 0; p--) {
            z = v[p - 1], y = v[p] -= MX;
        }
        z = v[n - 1];
        y = v[0] -= MX;
        sum -= DELTA;
    }
    return 0;
}

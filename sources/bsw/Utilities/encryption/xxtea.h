/**
  ******************************************************************************
  * @file    xxtea.h
  * @author  Davide Di Baccio (Evidence srl)
  * @version V1.0.0
  * @date    05-Jun-2017
  * @brief   Header file for Chypher block XXTEA.
  ******************************************************************************
  */

#ifndef XXTEA_H
#define XXTEA_H

//#include "BswCommon.h"

/*********************************
 * Global Prototype Declarations
 *********************************/

extern int32_t btea_encrypt(int32_t* v, int32_t n, int32_t* k);
extern int32_t btea_encrypt_word(int32_t v, int32_t* k);
extern int32_t btea_decrypt(int32_t* v, int32_t n, int32_t* k);

#endif      // XXTEA_H

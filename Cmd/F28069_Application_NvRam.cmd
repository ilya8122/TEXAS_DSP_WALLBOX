/*
//###########################################################################
//
// FILE:    F28069_RAM_CLA_C_lnk.cmd (modified by DDB)
//
// TITLE:   Linker Command File Boot-Loader EVESPA VMS
//
//###########################################################################
// $TI Release: F2806x Support Library v2.02.00.00 $ 
// $Release Date: Mon May 22 15:42:15 CDT 2017 $ 
// $Copyright:
// Copyright (C) 2009-2017 Texas Instruments Incorporated - http://www.ti.com/
//###########################################################################
*/

/* ======================================================
// For Code Composer Studio V2.2 and later
// ---------------------------------------
// In addition to this memory linker command file,
// add the header linker command file directly to the project.
// The header linker command file is required to link the
// peripheral structures to the proper locations within
// the memory map.
//
// The header linker files are found in <base>\headers\cmd
//
// For BIOS applications add:      F2806x_Headers_BIOS.cmd
// For nonBIOS applications add:   F2806x_Headers_nonBIOS.cmd
========================================================= */

/* Define the memory block start/length for the F2806x
   PAGE 0 will be used to organize program sections
   PAGE 1 will be used to organize data sections

   Notes:
         Memory blocks on F28069 are uniform (ie same
         physical memory) in both PAGE 0 and PAGE 1.
         That is the same memory region should not be
         defined for both PAGE 0 and PAGE 1.
         Doing so will result in corruption of program
         and/or data.

         Contiguous SARAM memory blocks can be combined
         if required to create a larger memory block.
*/
--define=_FLASH
--define=CLA_C=1

MEMORY
{
PAGE 0 :   /* Program Memory */
           /* Memory (RAM/FLASH/OTP) blocks can be moved to PAGE1 for data allocation */
/*   RAML0          : origin = 0x008000, length = 0x000800 */           /* on-chip RAM block L0 */
/*   RAML1          : origin = 0x008800, length = 0x000400 */           /* on-chip RAM block L1 */
   CLARAM3	        : origin = 0x009000, length = 0x001000          /* on-chip RAM block L3 used by CLA Program */
   RAML4            : origin = 0x00A000, length = 0x002000          /* on-chip RAM block L4 used by Ram Functions */
   /* RAML5L8    	 	: origin = 0x00C000, length = 0x008000 */
   RAML8            : origin = 0x012000, length = 0x002000          /* on-chip RAM block L8 */
   OTP              : origin = 0x3D7800, length = 0x000400          /* on-chip OTP */

/*   FLASHH           : origin = 0x3D8040, length = 0x003FC0  */        /* on-chip FLASH-H */
/*   FLASHG           : origin = 0x3DC000, length = 0x004000  */        /* on-chip FLASH-G */
   FLASHH_G_F         : origin = 0x3D8040, length = 0x00C000-0x40
   // FLASHF          : origin = 0x3E0000, length = 0x004000          /* on-chip FLASH-F */
   FLASHE           : origin = 0x3E4040, length = 0x003FC0          /* on-chip FLASH-E */
   FLASHD           : origin = 0x3E8000, length = 0x004000          /* on-chip FLASH-D */
   FLASHC           : origin = 0x3EC000, length = 0x004000          /* on-chip FLASH-C */
   FLASHA           : origin = 0x3F4040, length = 0x003F40          /* on-chip FLASH-A */
   CSM_RSVD         : origin = 0x3F7F80, length = 0x000076          /* Part of FLASH-A.  Program with all 0x0000 when CSM is in use. */
   BEGIN            : origin = 0x3F7FF6, length = 0x000002          /* Part of FLASH-A.  Used for "boot to Flash" bootloader mode. */
   CSM_PWL_P0       : origin = 0x3F7FF8, length = 0x000008          /* Part of FLASH-A.  CSM password locations in FLASHA */

   FPUTABLES        : origin = 0x3FD860, length = 0x0006A0	        /* FPU Tables in Boot ROM */
   IQTABLES         : origin = 0x3FDF00, length = 0x000B50          /* IQ Math Tables in Boot ROM */
   IQTABLES2        : origin = 0x3FEA50, length = 0x00008C          /* IQ Math Tables in Boot ROM */
   IQTABLES3        : origin = 0x3FEADC, length = 0x0000AA	        /* IQ Math Tables in Boot ROM */

   ROM              : origin = 0x3FF3B0, length = 0x000C10          /* Boot ROM */
   RESET            : origin = 0x3FFFC0, length = 0x000002          /* part of boot ROM  */
   VECTORS          : origin = 0x3FFFC2, length = 0x00003E          /* part of boot ROM  */


   FLASHB           : origin = 0x3F0040, length = 0x003FC0          /* on-chip FLASH-B */

PAGE 1 :   /* Data Memory */
           /* Memory (RAM/FLASH/OTP) blocks can be moved to PAGE0 for program allocation */
           /* Registers remain on PAGE1                                                  */

   RAMM0_RSVD       : origin = 0x000000, length = 0x000050          /* on-chip RAM block M0 */
   RAMM0            : origin = 0x000050, length = 0x000400-0x50     /* on-chip RAM block M0 */
   RAMM1            : origin = 0x000400, length = 0x000400          /* on-chip RAM block M1 */
   CLARAM0          : origin = 0x008800, length = 0x000400          /* on-chip RAM block L1 used by CLA Data*/
   CLARAM1          : origin = 0x008C00, length = 0x000400          /* on-chip RAM block L2 used by CLA Data*/
   CLARAM2	        : origin = 0x008000, length = 0x000800-2        /* on-chip RAM block L0 used by CLA Data*/
/*   RAML3            : origin = 0x009000, length = 0x001000 */          /* on-chip RAM block L3 */
/*   RAML4            : origin = 0x00A000, length = 0x002000 */          /* on-chip RAM block L4 */
   RAML5            : origin = 0x00C002, length = 0x001FFE          /* on-chip RAM block L5 */
   RAML6            : origin = 0x00E000, length = 0x002000          /* on-chip RAM block L6 */
   RAML7            : origin = 0x010000, length = 0x002000          /* on-chip RAM block L7 */
   USB_RAM          : origin = 0x040000, length = 0x000800          /* USB RAM		  */
//   FLASHB           : origin = 0x3F0040, length = 0x003FC0          /* on-chip FLASH-B */

   CLA1_MSGRAMLOW       : origin = 0x001480, length = 0x000080
   CLA1_MSGRAMHIGH      : origin = 0x001500, length = 0x000080
}

SECTIONS
{
   /* Allocate program areas: */
   .cinit              : > FLASHH_G_F,		          		PAGE = 0
   .pinit              : > FLASHH_G_F,                 		PAGE = 0
   .text               : >> FLASHH_G_F,                 		PAGE = 0
   codestart           : > BEGIN,                           PAGE = 0, TYPE = NOLOAD

   calib_ram_1          : > FLASHD,
                            START(_calib_ram_1_start),      PAGE = 0
   calib_ram_2          : > FLASHC,
                            START(_calib_ram_2_start),      PAGE = 0

   ramfuncs            : LOAD = FLASHH_G_F,
                         RUN = RAML4,
                         LOAD_START(_RamfuncsLoadStart),
                         LOAD_END(_RamfuncsLoadEnd),
                         RUN_START(_RamfuncsRunStart),
                         LOAD_SIZE(_RamfuncsLoadSize),      PAGE = 0

   .TI.ramfunc      : LOAD = FLASHH_G_F,
                      RUN = RAML8, /* RAML5L8 */
                      LOAD_START(RamfuncsLoadStart),
                      LOAD_SIZE(RamfuncsLoadSize),
                      LOAD_END(RamfuncsLoadEnd),
                      RUN_START(RamfuncsRunStart),
                      RUN_SIZE(RamfuncsRunSize),
                      RUN_END(RamfuncsRunEnd),
                      PAGE = 0, ALIGN(4)

   csmpasswds          : > CSM_PWL_P0,                      PAGE = 0, TYPE = NOLOAD
   csm_rsvd            : > CSM_RSVD,                        PAGE = 0, TYPE = NOLOAD

/* Allocate uninitialized data sections: */
   .stack              : > RAMM0,                           PAGE = 1
   .ebss               : > RAML5|RAML6,                           PAGE = 1, RUN_START(_ebss_start), RUN_SIZE(_ebss_size)
   .esysmem            : > RAML5|RAML6,                           PAGE = 1
   .cio                : >> RAML5|RAML6,                           PAGE = 1

/* CLA C compiler sections */
   //
   // Must be allocated to memory the CLA has write access to
   //
   .scratchpad         : > CLARAM0,                         PAGE = 1
   .bss_cla		       : > CLARAM0,                         PAGE = 1
   .const_cla	       : > CLARAM0,                         PAGE = 1
   CLAscratch          : > CLARAM0,                         PAGE = 1

/* Initialized sections to go in Flash */
   /* For SDFlash to program these, they must be allocated to page 0 */
   .econst             : >> FLASHH_G_F,  	             	PAGE = 0
   .switch             : > FLASHH_G_F,                 		PAGE = 0

/* Allocate FPU math areas: */
   FPUmathTables       : > FPUTABLES,                       PAGE = 0, TYPE = NOLOAD
   
   Cla1Prog			   : LOAD = FLASHH_G_F,
   						 RUN = CLARAM3,
   						 LOAD_START(_Cla1ProgLoadStart),
   						 LOAD_END(_Cla1ProgLoadEnd),
   						 RUN_START(_Cla1ProgRunStart),
   						 LOAD_SIZE(_Cla1ProgLoadSize), 		    PAGE = 0

   CLA1mathTables	   : LOAD = FLASHH_G_F,
                         RUN = CLARAM1,
                         LOAD_START(_CLA1mathTablesLoadStart),
						 LOAD_END(_CLA1mathTablesLoadEnd),	
                         LOAD_SIZE(_CLA1mathTablesLoadSize),
                         RUN_START(_CLA1mathTablesRunStart),    PAGE = 1
	
   Cla1ToCpuMsgRAM	   : > CLA1_MSGRAMLOW, 				        PAGE = 1
   CpuToCla1MsgRAM	   : > CLA1_MSGRAMHIGH,				        PAGE = 1
   Cla1DataRam0		   : > CLARAM0,
                         START(_Cla1DataRam0Start),
                         SIZE(_Cla1DataRam0Size),               PAGE = 1
   Cla1DataRam1        : > CLARAM1
                         START(_Cla1DataRam1Start),
                         SIZE(_Cla1DataRam1Size),               PAGE = 1
   Cla1DataRam2        : > CLARAM2
                         START(_Cla1DataRam2Start),
                         SIZE(_Cla1DataRam2Size),               PAGE = 1

/* Uncomment the section below if calling the IQNexp() or IQexp()
   functions from the IQMath.lib library in order to utilize the
   relevant IQ Math table in Boot ROM (This saves space and Boot ROM
   is 1 wait-state). If this section is not uncommented, IQmathTables2
   will be loaded into other memory (SARAM, Flash, etc.) and will take
   up space, but 0 wait-state is possible.
*/
/*
   IQmathTables2    : > IQTABLES2, PAGE = 0, TYPE = NOLOAD
   {

              IQmath.lib<IQNexpTable.obj> (IQmathTablesRam)

   }
*/
/* Uncomment the section below if calling the IQNasin() or IQasin()
   functions from the IQMath.lib library in order to utilize the
   relevant IQ Math table in Boot ROM (This saves space and Boot ROM
   is 1 wait-state). If this section is not uncommented, IQmathTables2
   will be loaded into other memory (SARAM, Flash, etc.) and will take
   up space, but 0 wait-state is possible.
*/
/*
   IQmathTables3    : > IQTABLES3, PAGE = 0, TYPE = NOLOAD
   {

              IQmath.lib<IQNasinTable.obj> (IQmathTablesRam)

   }
*/

   /* .reset is a standard section used by the compiler.  It contains the */
   /* the address of the start of _c_int00 for C Code.   /*
   /* When using the boot ROM this section and the CPU vector */
   /* table is not needed.  Thus the default type is set here to  */
   /* DSECT  */
   .sysmem             : > RAMM1,								PAGE = 1
   .reset              : > RESET,                               PAGE = 0, TYPE = DSECT
   vectors             : > VECTORS,                             PAGE = 0, TYPE = DSECT

}

/*
//===========================================================================
// End of file.
//===========================================================================
*/

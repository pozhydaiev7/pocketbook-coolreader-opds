/*
 * The registers d8-d15 are kept out of the code of the program on a PocketBook reader.
 *
 * By the rules of ARM (AAPCS) a function gives the registers d8-d15 back as it got them, so a
 * compiler keeps values in them over a call: doubles, and gcc 4.8 of the SDK, which has NEON by
 * default, 64-bit integers too. The firmware of a colour reader does not follow the rule. In the
 * log of 0.0.8.6-opds from a PocketBook 700 Era Color the moment an event began, kept in d8 by
 * main_handler, came back from the drawing of the event as 0xff0000ff0000ff00 (a mask of every
 * third byte: code for pixels of three bytes), in every event that drew.
 *
 * A register declared here as a global register variable is not used by the compiler for anything
 * else in the file. The program does not read or write these variables, with one exception: the
 * watch in pb_vfpguard.cpp, which puts the registers back after a call of the firmware.
 *
 * The compiler includes this file into every source file of the program before anything else
 * (-include, the CMakeLists.txt of the root): such a variable has to be declared before the first
 * function of a file. "-ffixed-d8" does not do it: gcc 4.8 takes the option and uses the
 * registers as before.
 *
 * The libraries built apart keep using the registers, properly (they save them and put them
 * back): PDF and DjVu (dev/pdfdjvu) and libjpeg-turbo, which has compiler flags of its own. No
 * call of the firmware is made under their code.
 */
#ifndef PB_VFP_RESERVE_H
#define PB_VFP_RESERVE_H

#if defined(__arm__) && defined(__GNUC__) && !defined(__ASSEMBLER__)
register double pb_reserved_d8 __asm__("d8");
register double pb_reserved_d9 __asm__("d9");
register double pb_reserved_d10 __asm__("d10");
register double pb_reserved_d11 __asm__("d11");
register double pb_reserved_d12 __asm__("d12");
register double pb_reserved_d13 __asm__("d13");
register double pb_reserved_d14 __asm__("d14");
register double pb_reserved_d15 __asm__("d15");
#define PB_VFP_RESERVED 1
#endif

#endif

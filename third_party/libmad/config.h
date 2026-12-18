#ifndef LIBMAD_CONFIG_H
#define LIBMAD_CONFIG_H

#if !defined(FPM_ARM) && !defined(FPM_INTEL) && !defined(FPM_MIPS) && !defined(FPM_SPARC) && !defined(FPM_PPC) && !defined(FPM_DEFAULT)
#define FPM_64BIT 1
#endif
#if !defined(OPT_SPEED) && !defined(OPT_ACCURACY)
#define OPT_ACCURACY 1
#endif
#define NDEBUG 1

#define SIZEOF_INT 4
#define SIZEOF_LONG 4
#define SIZEOF_LONG_LONG 8

#define HAVE_LIMITS_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STDINT_H 1
#define HAVE_STRING_H 1
#define HAVE_ERRNO_H 1
#define HAVE_SYS_TYPES_H 1
#define STDC_HEADERS 1

#define PACKAGE "libmad"
#define VERSION "0.15.1b"

#endif /* LIBMAD_CONFIG_H */

#ifndef UAE_SYSCONFIG_H
#define UAE_SYSCONFIG_H

#define PACKAGE_NAME "UAE"
#define PACKAGE_VERSION "0.8.29"
#define PACKAGE_STRING "UAE 0.8.29"
#define PACKAGE_TARNAME "uae"
#define PACKAGE_BUGREPORT ""
#define TARGET_NAME "sdl2"

/* Types & sizes (LP64 on Linux x86_64 and ARM64) */
#define SIZEOF_CHAR 1
#define SIZEOF_SHORT 2
#define SIZEOF_INT 4
#define SIZEOF_LONG 8
#define SIZEOF_LONG_LONG 8
#define SIZEOF_VOID_P 8
#define SIZEOF___INT64 0

/* Standard headers */
#define STDC_HEADERS 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRINGS_H 1
#define HAVE_MEMORY_H 1
#define HAVE_UNISTD_H 1
#define HAVE_FCNTL_H 1
#define HAVE_DIRENT_H 1
#define HAVE_SYS_TIME_H 1
#define TIME_WITH_SYS_TIME 1
#define HAVE_UTIME_H 1
#define HAVE_UTIME_NULL 1
#define HAVE_SYS_PARAM_H 1
#define HAVE_SYS_MOUNT_H 1
#define HAVE_SYS_VFS_H 1
#define HAVE_SYS_STATFS_H 1
#define HAVE_SYS_STATVFS_H 1
#define HAVE_SYS_IOCTL_H 1
#define HAVE_TERMIOS_H 1
#define HAVE_SIGNAL_H 1
#define HAVE_ERRNO_H 1
#define HAVE_VALUES_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_STDINT_H 1

/* Functions */
#define HAVE_GETCWD 1
#define HAVE_GETOPT 1
#define HAVE_STRDUP 1
#define HAVE_STRSTR 1
#define HAVE_STRERROR 1
#define HAVE_STRCASECMP 1
#define HAVE_GETTIMEOFDAY 1
#define HAVE_SIGACTION 1
#define HAVE_MKDIR 1
#define HAVE_RMDIR 1
#define HAVE_SELECT 1
#define HAVE_TCGETATTR 1
#define HAVE_CFMAKERAW 1
#define HAVE_READDIR_R 1
#define HAVE_VPRINTF 1
#define HAVE_VSPRINTF 1
#define HAVE_VFPRINTF 1
#define HAVE_SETITIMER 1
#define HAVE_USLEEP 1
#define HAVE_NANOSLEEP 1
#define HAVE_BCOPY 1
#define HAVE_MEMCPY 1
#define HAVE_MEMMOVE 1
#define HAVE_MEMSET 1
#define HAVE_ISNAN 1
#define HAVE_ISINF 1

/* Filesystem usage */
#define STAT_STATVFS 1
#define MOUNTED_GETMNTENT1 1

/* Features */
#define RETSIGTYPE void
#define X_DISPLAY_MISSING 1
#define MULTIPLICATION_PROFITABLE 1
#define USE_COMPILER 0
#define SUPPORT_THREADS 1
#define USE_SDL 1
#define USE_SDL_SOUND 1
#define AGA 1
#define AUTOCONFIG 1
#define FILESYS 1
#define FPUEMU 1
#define CPUEMU_0 1
#define SAVESTATE 1
#undef USE_COMPILER
#undef JIT
#undef CPUEMU_5
#undef CPUEMU_6
#undef MMU
#undef ENFORCER
#undef ACTION_REPLAY

/* Disabled optional heavy subsystems */
#undef PICASSO96
#define screen_is_picasso 0
#undef BSDSOCKET
#undef SCSIEMU
#undef DEBUGGER
#undef USE_ZFILE
#undef A_ZIP
#undef A_RAR
#undef A_LHA
#undef A_LZX
#undef A_DMS

/* Inline & calling convention */
#ifndef __inline__
#define __inline__ inline
#endif
#ifndef REGPARAM
#define REGPARAM
#endif

#endif /* UAE_SYSCONFIG_H */

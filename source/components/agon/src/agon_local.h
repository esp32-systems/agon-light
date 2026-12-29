// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_local.h
//      Purpose :   What the machine's parts ask of each other
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "storage_module.h"

#define FF_PORT         (0x10)

enum { FF_MOUNT,FF_OPEN,FF_CLOSE,FF_READ,FF_WRITE,FF_LSEEK,FF_TRUNCATE,FF_SYNC,FF_OPENDIR,FF_CLOSEDIR,FF_READDIR,FF_STAT,FF_MKDIR,FF_UNLINK,
       FF_RENAME,FF_CHDIR,FF_GETCWD,FF_GETFREE,FF_GETLABEL,FF_SETLABEL };

#ifdef RUNTIME
#define ROM_DIRECTORY   "/roms/agon-light"
#define HOME            ""
#else
#define ROM_DIRECTORY   STG_ROMS "agon-light"
#define HOME            "/agon-light"                                                     // The rest of the board's card is for other things.
#endif

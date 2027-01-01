// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_files.c
//      Purpose :   A folder of the storage, as the Agon's card
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      MOS's FatFs is replaced : see agon_rom.c. Its arguments are on the stack, three bytes each and four for a long, after the
//      return address. Programs look in its structures, so what they can use there is kept right :
//
//      FIL         11 the file's size (4 bytes)   15 flags   16 error   17 where it has got to (4 bytes)
//      DIR         15 where it has got to (4 bytes)
//      FILINFO     0 size (4 bytes)   4 date   6 time   8 attributes   9 its short name (13 bytes)   22 its name (256 bytes)
//      FATFS       0 type   9 sectors in a cluster (2 bytes)   26 clusters (4 bytes)
//
//      5 (2 bytes) of the first two, which is FatFs's own, is the number of ours.
//

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "agon_module.h"
#include "agon_local.h"

enum { OK,DISK_ERROR,INTERNAL,NOT_READY,NO_FILE,NO_PATH,INVALID_NAME,DENIED,EXISTS,INVALID_OBJECT };

#define FILES           (24)
#define DIRECTORIES     (8)
#define PATH_SIZE       (256)
#define FIRST           (0x7FFF)                                                    // "handle" : the text that is read before anything else
#define FIRST_NAME      "/!boot.obey"
#define CLUSTER         (64)                                                        // Sectors : 32K

typedef struct { int32_t handle; } OPENED;
typedef struct { int32_t handle;bool isDone;char name[FS_MAXFILENAMESIZE + 1]; } LISTED;

static OPENED files[FILES];
static LISTED lists[DIRECTORIES];
static char current[PATH_SIZE] = "/";
static const char *first = NULL;                                                    // Instead of the first file that MOS does
static bool isFirstOpen = false;                                                    // It has been, so it isn't there any more
static char firstText[PATH_SIZE * 2];
static uint32_t volume = 0;                                                         // Where its FATFS is
static bool isAll = false;

void FILSetAll(int on) { isAll = on != 0; }
int FILGetAll(void) { return isAll; }
const char *FILFolder(void) { return isAll ? "" : HOME "/card"; }
void FILSetFirst(const char *text) { first = NULL;if (text != NULL) { snprintf(firstText,sizeof(firstText),"%s",text);first = firstText; } }

// *******************************************************************************************
//
//                                    The Agon's memory
//
// *******************************************************************************************

static uint32_t _Get(uint32_t a,int bytes) { uint32_t v = 0;for (int i = 0;i < bytes;i++) v |= (uint32_t)MCHPeek(a + i) << (i * 8);return v; }
static void _Put(uint32_t a,uint32_t v,int bytes) { for (int i = 0;i < bytes;i++) MCHPoke(a + i,v >> (i * 8)); }
static uint32_t _Argument(int n) { return _Get(ez80.spl + 3 + n * 3,3); }
static void _GetText(uint32_t a,char *to,int size) { while (size-- > 1 && (*to = MCHPeek(a++)) != '\0') to++;*to = '\0'; }
static void _PutText(uint32_t a,const char *from,int size) {
    while (size-- > 1 && *from != '\0') MCHPoke(a++,*from++);
    MCHPoke(a,0);
}

// *******************************************************************************************
//
//                                         Names
//
// *******************************************************************************************

/**
 * @brief      What the Agon calls it, from its root : "/games/x.bin". Then _Host() is where it is on the storage.
 */
static int _Resolve(uint32_t address,char *path) {
    char text[PATH_SIZE];
    _GetText(address,text,sizeof(text));
    const char *p = text;
    if (p[0] >= '0' && p[0] <= '9' && p[1] == ':') p += 2;
    if (*p == '/' || *p == '\\') path[0] = '\0'; else snprintf(path,PATH_SIZE,"%s",(strcmp(current,"/") == 0) ? "" : current);
    while (*p != '\0') {
        while (*p == '/' || *p == '\\') p++;
        int size = strcspn(p,"/\\");
        if (size == 0) break;
        int end = strlen(path);
        if (size == 2 && p[0] == '.' && p[1] == '.') { char *last = strrchr(path,'/');if (last != NULL) *last = '\0'; }
        else if (size != 1 || p[0] != '.') {
            int used = size;
            while (used > 0 && (p[used - 1] == ' ' || p[used - 1] == '.')) used--;  // FAT names don't end with these.
            for (int i = 0;i < used;i++) if ((uint8_t)p[i] < ' ' || strchr("\"*:<>?|\x7F",p[i]) != NULL) return INVALID_NAME;
            if (used == 0 || end + used + 2 > PATH_SIZE) return INVALID_NAME;
            path[end++] = '/';memcpy(path + end,p,used);path[end + used] = '\0';
        }
        p += size;
    }
    if (path[0] == '\0') strcpy(path,"/");
    return OK;
}

static bool _Next(int32_t h,FSOBJECTINFO *o) {                                      // Those whose names are too long aren't seen
    int32_t e;
    while ((e = FSReadDirectory(h,o)) == FSERR_BADNAME) {}
    return e == 0;
}

static bool _Host(const char *path,char *host,int size) {
    if (snprintf(host,size,"%s%s",FILFolder(),(strcmp(path,"/") == 0) ? "" : path) >= size) return false;
    if (host[0] == '\0') strcpy(host,"/");
    #ifdef RUNTIME                                                                  // Capitals matter on Linux, and don't here.
    FSOBJECTINFO o;
    if (strcmp(host,"/") == 0 || FSStatus(host,&o) >= 0) return true;
    char made[FS_MAXFILENAMESIZE + 1] = "";
    for (char *p = host + 1;p != NULL && *p != '\0';) {
        char *next = strchr(p,'/');
        const int length = next ? next - p : (int)strlen(p),end = strlen(made);
        const int32_t h = FSOpenDirectory(end ? made : "/");
        bool isFound = false;
        while (h >= 0 && !isFound && _Next(h,&o)) isFound = (int)strlen(o.name) == length && strncasecmp(o.name,p,length) == 0;
        if (h >= 0) FSCloseDirectory(h);
        snprintf(made + end,sizeof(made) - end,"/%.*s",length,isFound ? o.name : p);
        p = next ? next + 1 : NULL;
    }
    snprintf(host,size,"%s",made);
    #endif
    return true;
}

static int _Find(int n,char *path,char *host) {
    const int error = _Resolve(_Argument(n),path);
    return error ? error : _Host(path,host,FS_MAXFILENAMESIZE + 1) ? OK : INVALID_NAME;
}

static bool _IsDirectory(char *host) {
    FSOBJECTINFO o;
    return strcmp(host,FILFolder()) == 0 || strcmp(host,"/") == 0 || (FSStatus(host,&o) >= 0 && o.isDirectory);
}

static int _Missing(const char *host) {                                             // Is it the file, or where it should be ?
    char folder[FS_MAXFILENAMESIZE + 1];
    snprintf(folder,sizeof(folder),"%s",host);
    char *last = strrchr(folder,'/');
    if (last == NULL || last == folder) return NO_FILE;
    *last = '\0';
    return _IsDirectory(folder) ? NO_FILE : NO_PATH;
}

// *******************************************************************************************
//
//                                         Files
//
// *******************************************************************************************

static OPENED *_File(uint32_t fil) {
    const uint32_t n = _Get(fil + 5,2) - 1;
    return (n < FILES && files[n].handle >= 0) ? &files[n] : NULL;
}

static int _Open(void) {
    char path[PATH_SIZE],host[FS_MAXFILENAMESIZE + 1];
    const uint32_t fil = _Argument(0);
    const int mode = _Argument(2) & 0xFF;
    int n = 0;
    _Put(fil,0,3);_Put(fil + 5,0,2);
    const int error = _Find(1,path,host);
    if (error) return error;
    while (n < FILES && files[n].handle >= 0) n++;
    if (n == FILES) return 18;                                                      // Too many
    int32_t handle = -1,size = 0;
    if (first != NULL && !isFirstOpen && strcasecmp(path,FIRST_NAME) == 0 && !(mode & 2)) { handle = FIRST;size = strlen(first);isFirstOpen = true; }
    else {
        FSOBJECTINFO o;
        const bool isThere = FSStatus(host,&o) >= 0;
        if (isThere && o.isDirectory) return NO_FILE;
        if ((mode & 0x04) && isThere) return EXISTS;                                // FA_CREATE_NEW
        if (!isThere && (mode & 0x1C) == 0) return _Missing(host);
        const bool isMade = (mode & 0x0C) || !isThere;                              // Empty
        if (isThere && o.isProtected && (mode & 2)) return DENIED;
        if (isMade) {
            const int32_t h = FSOpenMode(host,FSMODE_WRITE | FSMODE_CREATE);
            if (h < 0) return _Missing(host) == NO_PATH ? NO_PATH : DENIED;
            FSClose(h);
        }
        handle = FSOpenMode(host,((mode & 1) ? FSMODE_READ : 0) | ((mode & 2) ? FSMODE_READ | FSMODE_WRITE : 0));
        if (handle < 0) return DENIED;
        size = isMade ? 0 : o.size;
    }
    files[n].handle = handle;
    for (int i = 0;i < 36;i++) MCHPoke(fil + i,0);
    _Put(fil,volume,3);_Put(fil + 3,1,2);_Put(fil + 5,n + 1,2);
    _Put(fil + 7,2,4);_Put(fil + 11,size,4);
    _Put(fil + 15,mode & 3,1);
    if ((mode & 0x30) == 0x30) _Put(fil + 17,size,4);                               // At its end
    return OK;
}

static int _Close(void) {
    const uint32_t fil = _Argument(0);
    OPENED *f = _File(fil);
    if (f == NULL) return INVALID_OBJECT;
    bool ok = true;
    if (f->handle != FIRST) ok = FSClose(f->handle) >= 0;
    f->handle = -1;
    _Put(fil,0,3);_Put(fil + 5,0,2);
    return ok ? OK : DISK_ERROR;
}

static int _Transfer(bool isWrite) {
    uint8_t buffer[2048];
    const uint32_t fil = _Argument(0);
    uint32_t address = _Argument(1),wanted = _Argument(2),done = 0,at = _Get(fil + 17,4);
    const uint32_t count = _Argument(3),size = _Get(fil + 11,4);
    OPENED *f = _File(fil);
    if (count != 0) _Put(count,0,3);
    if (f == NULL) return INVALID_OBJECT;
    if (!(_Get(fil + 15,1) & (isWrite ? 2 : 1))) return DENIED;
    if (!isWrite && wanted > size - at) wanted = (at < size) ? size - at : 0;
    int error = OK;
    if (f->handle != FIRST && wanted != 0) { STGLoading();if (FSSeek(f->handle,at) < 0) error = DISK_ERROR; }
    while (error == OK && done < wanted) {
        int part = wanted - done;
        if (part > (int)sizeof(buffer)) part = sizeof(buffer);
        if (isWrite) {
            for (int i = 0;i < part;i++) buffer[i] = MCHPeek(address + done + i);
            if (FSWrite(f->handle,buffer,part) != part) { error = DISK_ERROR;break; }
        } else {
            if (f->handle == FIRST) memcpy(buffer,first + at + done,part);
            else if (FSRead(f->handle,buffer,part) != part) { error = DISK_ERROR;break; }
            for (int i = 0;i < part;i++) MCHPoke(address + done + i,buffer[i]);
        }
        done += part;
    }
    at += done;
    _Put(fil + 17,at,4);
    if (isWrite && at > size) _Put(fil + 11,at,4);
    if (count != 0) _Put(count,done,3);
    return error;
}

static int _Seek(void) {
    const uint32_t fil = _Argument(0),size = _Get(fil + 11,4);
    uint32_t to = _Argument(1) | (_Argument(2) << 24);
    OPENED *f = _File(fil);
    if (f == NULL) return INVALID_OBJECT;
    if (to > size) {
        if (!(_Get(fil + 15,1) & 2) || f->handle == FIRST) to = size;
        else {                                                                      // It grows.
            const uint8_t nothing[256] = { 0 };
            FSSeek(f->handle,size);
            for (uint32_t at = size;at < to;) {
                const int part = (to - at > sizeof(nothing)) ? (int)sizeof(nothing) : (int)(to - at);
                if (FSWrite(f->handle,(void *)nothing,part) != part) return DISK_ERROR;
                at += part;
            }
            _Put(fil + 11,to,4);
        }
    }
    _Put(fil + 17,to,4);
    return OK;
}

static int _Truncate(void) {
    const uint32_t fil = _Argument(0),size = _Get(fil + 17,4);
    OPENED *f = _File(fil);
    if (f == NULL) return INVALID_OBJECT;
    if (!(_Get(fil + 15,1) & 2) || f->handle == FIRST) return DENIED;
    if (size >= _Get(fil + 11,4)) return OK;
    if (FSSeek(f->handle,size) < 0 || FSTruncate(f->handle) < 0) return DISK_ERROR;
    _Put(fil + 11,size,4);
    return OK;
}

// *******************************************************************************************
//
//                                      Directories
//
// *******************************************************************************************

static void _PutInformation(uint32_t to,const FSOBJECTINFO *o) {
    _Put(to,o->isDirectory ? 0 : o->size,4);
    _Put(to + 4,o->date,2);_Put(to + 6,o->time,2);
    _Put(to + 8,(o->isDirectory ? 0x10 : 0x20) | (o->isHidden ? 0x02 : 0) | (o->isProtected ? 0x01 : 0),1);
    _Put(to + 9,0,1);
    _PutText(to + 22,o->name,256);
}

static LISTED *_List(uint32_t dir) {
    const uint32_t n = _Get(dir + 5,2) - 1;
    return (n < DIRECTORIES && lists[n].handle >= 0) ? &lists[n] : NULL;
}

static int _OpenDirectory(void) {
    char path[PATH_SIZE],host[FS_MAXFILENAMESIZE + 1];
    const uint32_t dir = _Argument(0);
    static int next = 0;
    _Put(dir + 5,0,2);
    const int error = _Find(1,path,host);
    if (error) return error;
    if (!_IsDirectory(host)) return NO_PATH;
    int n = 0;
    while (n < DIRECTORIES && lists[n].handle >= 0) n++;
    if (n == DIRECTORIES) { n = next++ % DIRECTORIES;FSCloseDirectory(lists[n].handle); } // Some programs never close them.
    lists[n].handle = FSOpenDirectory(host);
    if (lists[n].handle < 0) return NO_PATH;
    snprintf(lists[n].name,sizeof(lists[n].name),"%s",host);lists[n].isDone = false;
    _Put(dir,volume,3);_Put(dir + 3,1,2);_Put(dir + 5,n + 1,2);_Put(dir + 15,0,4);
    return OK;
}

static int _CloseDirectory(void) {
    LISTED *l = _List(_Argument(0));
    if (l == NULL) return INVALID_OBJECT;
    FSCloseDirectory(l->handle);l->handle = -1;
    _Put(_Argument(0) + 5,0,2);
    return OK;
}

static int _ReadDirectory(void) {
    const uint32_t dir = _Argument(0),to = _Argument(1);
    LISTED *l = _List(dir);
    FSOBJECTINFO o;
    if (l == NULL) return INVALID_OBJECT;
    if (to == 0) {                                                                  // From the start again
        FSCloseDirectory(l->handle);l->handle = FSOpenDirectory(l->name);l->isDone = false;
        _Put(dir + 15,0,4);
        return (l->handle < 0) ? DISK_ERROR : OK;
    }
    do {
        if (!_Next(l->handle,&o)) {
            if (first == NULL || isFirstOpen || l->isDone || strcmp(l->name,FILFolder()[0] ? FILFolder() : "/") != 0) { _Put(to + 22,0,1);return OK; }
            memset(&o,0,sizeof(o));strcpy(o.name,FIRST_NAME + 1);l->isDone = true;  // MOS looks for it in the list.
        }
    } while (strcmp(o.name,".") == 0 || strcmp(o.name,"..") == 0);
    _PutInformation(to,&o);
    _Put(dir + 15,_Get(dir + 15,4) + 32,4);
    return OK;
}

static int _Status(void) {
    char path[PATH_SIZE],host[FS_MAXFILENAMESIZE + 1];
    FSOBJECTINFO o;
    const int error = _Find(0,path,host);
    if (error || strcmp(path,"/") == 0) return error ? error : INVALID_NAME;
    if (FSStatus(host,&o) < 0) return _Missing(host);
    if (_Argument(1) != 0) _PutInformation(_Argument(1),&o);
    return OK;
}

static int _ChangeDirectory(void) {
    char path[PATH_SIZE],host[FS_MAXFILENAMESIZE + 1];
    const int error = _Find(0,path,host);
    if (error) return error;
    if (!_IsDirectory(host)) return NO_PATH;
    strcpy(current,path);
    #ifdef RUNTIME                                                                  // As it is really called
    snprintf(current,sizeof(current),"%s",host + strlen(FILFolder()));
    if (current[0] == '\0') strcpy(current,"/");
    #endif
    return OK;
}

static int _Change(int function) {                                                  // Make, delete or rename
    char path[PATH_SIZE],host[FS_MAXFILENAMESIZE + 1],to[PATH_SIZE],toHost[FS_MAXFILENAMESIZE + 1];
    FSOBJECTINFO o;
    int error = _Find(0,path,host);
    if (error) return error;
    if (strcmp(path,"/") == 0) return (function == FF_MKDIR) ? EXISTS : INVALID_NAME;
    const bool isThere = FSStatus(host,&o) >= 0;
    if (function == FF_MKDIR) return isThere ? EXISTS : (FSCreateDirectory(host) >= 0) ? OK : _Missing(host) == NO_PATH ? NO_PATH : DENIED;
    if (!isThere) return _Missing(host);
    if (function == FF_UNLINK) return (o.isProtected || strcmp(path,current) == 0 || FSRemove(host) < 0) ? DENIED : OK;
    error = _Find(1,to,toHost);
    if (error) return error;
    if (strcasecmp(path,to) != 0 && FSStatus(toHost,&o) >= 0) return EXISTS;
    return (FSRename(host,toHost) >= 0) ? OK : _Missing(toHost) == NO_PATH ? NO_PATH : DENIED;
}

static int _Free(void) {
    const uint32_t clusters = FSFreeSpace() / (CLUSTER / 2);
    if (_Argument(1) != 0) _Put(_Argument(1),clusters,4);
    if (_Argument(2) != 0) _Put(_Argument(2),volume,3);
    if (volume != 0) { _Put(volume,3,1);_Put(volume + 9,CLUSTER,2);_Put(volume + 26,clusters + 2,4); }
    return OK;
}

/**
 * @brief      One of them was called. Its result is what FatFs would return.
 */
void FILCall(int function) {
    if (!ROMIsPatched()) return;
    int result = OK;
    if (!STGIsAvailable() && function != FF_CLOSE) result = NOT_READY;
    else switch (function) {
        case FF_MOUNT: volume = _Argument(0);if (volume != 0) { _Put(volume,3,1);_Put(volume + 9,CLUSTER,2); }break;
        case FF_OPEN: result = _Open();break;
        case FF_CLOSE: result = _Close();break;
        case FF_READ: result = _Transfer(false);break;
        case FF_WRITE: result = _Transfer(true);break;
        case FF_LSEEK: result = _Seek();break;
        case FF_TRUNCATE: result = _Truncate();break;
        case FF_SYNC: { OPENED *f = _File(_Argument(0));result = (f == NULL) ? INVALID_OBJECT : (f->handle == FIRST || FSSync(f->handle) >= 0) ? OK : DISK_ERROR;break; }
        case FF_OPENDIR: result = _OpenDirectory();break;
        case FF_CLOSEDIR: result = _CloseDirectory();break;
        case FF_READDIR: result = _ReadDirectory();break;
        case FF_STAT: result = _Status();break;
        case FF_MKDIR: case FF_UNLINK: case FF_RENAME: result = _Change(function);break;
        case FF_CHDIR: result = _ChangeDirectory();break;
        case FF_GETCWD: _PutText(_Argument(0),current,_Argument(1));break;
        case FF_GETFREE: result = _Free();break;
        case FF_GETLABEL: if (_Argument(1) != 0) _PutText(_Argument(1),"AGON",12);if (_Argument(2) != 0) _Put(_Argument(2),0,4);break;
        case FF_SETLABEL: result = DENIED;break;
    }
    ez80.a = result;ez80.r[EZ_HL].l = result;
}

/**
 * @brief      Put BBC BASIC on the card, if it isn't there : where MOS looks for commands.
 */
void FILAddBASIC(void) {
    static const char *const places[] = { "/bin","/mos","" };
    char name[FS_MAXFILENAMESIZE + 1];
    FSOBJECTINFO o;
    if (!STGIsAvailable()) return;
    for (int i = 0;i < 3;i++) {
        snprintf(name,sizeof(name),"%s%s/bbcbasic.bin",FILFolder(),places[i]);
        if (FSStatus(name,&o) >= 0) return;
    }
    snprintf(name,sizeof(name),"%s/bin",FILFolder());
    FSCreateDirectory(name);
    snprintf(name,sizeof(name),"%s/bin/bbcbasic.bin",FILFolder());
    int size;
    const uint8_t *basic = ROMGetBASIC(&size);
    const int32_t h = FSOpenMode(name,FSMODE_WRITE | FSMODE_CREATE);
    if (h < 0) return;
    if (FSWrite(h,(void *)basic,size) != size) LOG("Can't write %s",name);
    FSClose(h);
}

void FILReset(void) {
    static bool isStarted = false;
    for (int i = 0;i < FILES;i++) { if (isStarted && files[i].handle >= 0 && files[i].handle != FIRST) FSClose(files[i].handle);files[i].handle = -1; }
    for (int i = 0;i < DIRECTORIES;i++) { if (isStarted && lists[i].handle >= 0) FSCloseDirectory(lists[i].handle);lists[i].handle = -1; }
    isStarted = true;
    strcpy(current,"/");volume = 0;isFirstOpen = false;                                 // (Restarting it starts the program again.)
    static char folder[] = HOME "/card",home[] = HOME "/";
    if (STGIsAvailable() && !isAll) { if (HOME[0]) { home[strlen(HOME)] = '\0';FSCreateDirectory("/software");FSCreateDirectory(home); } if (FSCreateDirectory(folder) >= 0) FILAddBASIC(); }
}

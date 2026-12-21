#pragma once
// Stand-in for the few Windows calls tune.h makes, so tools/i18n_test.cpp can build the real F8 description on Linux / with plain g++.
// Nothing here does anything except file opening (to read lang\<code>.json).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
typedef unsigned long DWORD;typedef long LONG;typedef int BOOL;typedef void* HANDLE;typedef void* HGLOBAL;typedef void* LPVOID;typedef const void* LPCVOID;
typedef unsigned long long ULONGLONG;typedef unsigned short WORD;typedef unsigned char BYTE;typedef wchar_t* LPWSTR;typedef const wchar_t* LPCWSTR;typedef void* HWND;typedef void* HINSTANCE;typedef unsigned long COLORREF;
typedef void* HDC;typedef void* HGLRC;typedef void* HMODULE;typedef void* HINTERNET;typedef unsigned UINT;typedef long HRESULT;
#define WINAPI
#define MAX_PATH 260
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define GMEM_MOVEABLE 2
#define CF_TEXT 1
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define OFN_EXPLORER 1
#define OFN_PATHMUSTEXIST 2
#define OFN_NOCHANGEDIR 4
#define OFN_OVERWRITEPROMPT 8
#define OFN_HIDEREADONLY 16
#define OFN_FILEMUSTEXIST 32
#define _TRUNCATE ((size_t)-1)
#define GetRValue(c) ((BYTE)(c))
#define GetGValue(c) ((BYTE)((c)>>8))
#define GetBValue(c) ((BYTE)((c)>>16))
#define RGB(r,g,b) ((COLORREF)((r)|((g)<<8)|((b)<<16)))
#define CP_UTF8 65001
struct FILETIME{DWORD dwLowDateTime,dwHighDateTime;};
union ULARGE_INTEGER{struct{DWORD LowPart,HighPart;};unsigned long long QuadPart;};
struct WIN32_FILE_ATTRIBUTE_DATA{DWORD dwFileAttributes;FILETIME ftCreationTime,ftLastAccessTime,ftLastWriteTime;DWORD nFileSizeHigh,nFileSizeLow;};
struct WIN32_FIND_DATAW{DWORD dwFileAttributes;FILETIME ftLastWriteTime;wchar_t cFileName[260];};
enum GET_FILEEX_INFO_LEVELS{GetFileExInfoStandard};
struct OPENFILENAMEW{DWORD lStructSize;HWND hwndOwner;LPCWSTR lpstrFilter;LPWSTR lpstrFile;DWORD nMaxFile;LPCWSTR lpstrTitle;DWORD Flags;LPCWSTR lpstrDefExt;};
struct STARTUPINFOW{DWORD cb;};struct PROCESS_INFORMATION{HANDLE hProcess,hThread;};
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
inline ULONGLONG GetTickCount64(){return 1000;}
inline BOOL OpenClipboard(HWND){return 0;}inline BOOL EmptyClipboard(){return 0;}inline BOOL CloseClipboard(){return 0;}
inline HGLOBAL GlobalAlloc(unsigned,size_t){return 0;}inline void* GlobalLock(HGLOBAL){return 0;}inline BOOL GlobalUnlock(HGLOBAL){return 0;}inline HGLOBAL GlobalFree(HGLOBAL){return 0;}inline size_t GlobalSize(HGLOBAL){return 0;}
inline HANDLE SetClipboardData(unsigned,HANDLE){return 0;}inline HANDLE GetClipboardData(unsigned){return 0;}
inline BOOL GetOpenFileNameW(OPENFILENAMEW*){return 0;}inline BOOL GetSaveFileNameW(OPENFILENAMEW*){return 0;}inline HWND GetForegroundWindow(){return 0;}
inline int wcsncpy_s(wchar_t*d,const wchar_t*s,size_t){wcscpy(d,s);return 0;}
inline int _wremove(const wchar_t*){return 0;}
inline BOOL GetFileAttributesExW(LPCWSTR,GET_FILEEX_INFO_LEVELS,void*){return 0;}
inline HANDLE FindFirstFileW(LPCWSTR,WIN32_FIND_DATAW*){return INVALID_HANDLE_VALUE;}inline BOOL FindNextFileW(HANDLE,WIN32_FIND_DATAW*){return 0;}inline BOOL FindClose(HANDLE){return 0;}
inline int CompareFileTime(const FILETIME*,const FILETIME*){return 0;}inline void GetSystemTimeAsFileTime(FILETIME*){}
inline int WideCharToMultiByte(UINT,DWORD,const wchar_t*,int,char*,int,const char*,BOOL*){return 0;}
inline BOOL CreateProcessW(LPCWSTR,LPWSTR,void*,void*,BOOL,DWORD,void*,LPCWSTR,STARTUPINFOW*,PROCESS_INFORMATION*){return 0;}
inline BOOL CloseHandle(HANDLE){return 1;}
inline HANDLE CreateThread(void*,size_t,LPTHREAD_START_ROUTINE,LPVOID,DWORD,DWORD*){return 0;}
inline LONG InterlockedCompareExchange(volatile LONG*d,LONG e,LONG c){LONG o=*d;if(o==c)*d=e;return o;}
inline LONG InterlockedExchange(volatile LONG*d,LONG v){LONG o=*d;*d=v;return o;}
inline FILE* _wfopen(const wchar_t*,const wchar_t*){return nullptr;}
inline FILE* _wfopen(const char* p,const wchar_t* m){std::string mm;for(;*m;m++)mm+=char(*m);return fopen(p,mm.c_str());}
inline int _wremove(const char*){return 0;}
inline BOOL GetFileAttributesExW(const char*,GET_FILEEX_INFO_LEVELS,void*){return 0;}
inline HANDLE FindFirstFileW(const char*,WIN32_FIND_DATAW*){return INVALID_HANDLE_VALUE;}
inline int strncpy_s(char*d,const char*s,size_t){strcpy(d,s);return 0;}
template<size_t N> inline int strncpy_s(char(&d)[N],const char*s,size_t){strncpy(d,s,N-1);d[N-1]=0;return 0;}

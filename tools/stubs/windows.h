// Minimal stand-ins for the few Windows names that tune.h / mxbui_plugin_api.h use, so the F8 JSON can be checked natively (g++ only).
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cwchar>
#define WINAPI
#define MAX_PATH 260
typedef void* HWND; typedef void* HANDLE; typedef void* HMODULE; typedef void* LPVOID; typedef void* HGLOBAL;
typedef unsigned long DWORD; typedef int BOOL; typedef unsigned int UINT; typedef const wchar_t* LPCWSTR; typedef wchar_t* LPWSTR; typedef const char* LPCSTR;
#define FALSE 0
#define TRUE 1
#define CF_UNICODETEXT 13
#define GMEM_MOVEABLE 2
#define OFN_EXPLORER 1
#define OFN_FILEMUSTEXIST 2
#define OFN_PATHMUSTEXIST 4
#define OFN_NOCHANGEDIR 8
#define OFN_HIDEREADONLY 16
#define OFN_OVERWRITEPROMPT 32
struct OPENFILENAMEW{DWORD lStructSize;HWND hwndOwner;LPCWSTR lpstrFilter;LPWSTR lpstrFile;DWORD nMaxFile;LPCWSTR lpstrTitle;DWORD Flags;LPCWSTR lpstrDefExt;LPCWSTR lpstrInitialDir;int nFilterIndex;};
struct STARTUPINFOW{DWORD cb;}; struct PROCESS_INFORMATION{HANDLE hProcess,hThread;};
inline HWND GetForegroundWindow(){return nullptr;}
inline BOOL GetOpenFileNameW(OPENFILENAMEW*){return 0;} inline BOOL GetSaveFileNameW(OPENFILENAMEW*){return 0;}
inline BOOL OpenClipboard(HWND){return 0;} inline BOOL CloseClipboard(){return 1;} inline BOOL EmptyClipboard(){return 1;}
inline HANDLE GetClipboardData(UINT){return nullptr;} inline HANDLE SetClipboardData(UINT,HANDLE){return nullptr;}
inline HGLOBAL GlobalAlloc(UINT,size_t){return nullptr;} inline void* GlobalLock(HGLOBAL){return nullptr;} inline BOOL GlobalUnlock(HGLOBAL){return 1;} inline HGLOBAL GlobalFree(HGLOBAL){return nullptr;}
inline BOOL CreateProcessW(LPCWSTR,LPWSTR,void*,void*,BOOL,DWORD,void*,LPCWSTR,STARTUPINFOW*,PROCESS_INFORMATION*){return 0;}
inline BOOL CloseHandle(HANDLE){return 1;}
inline HANDLE CreateThread(void*,size_t,DWORD(*)(LPVOID),LPVOID,DWORD,DWORD*){return nullptr;}
typedef unsigned long long ULONGLONG;
inline ULONGLONG GetTickCount64(){return 0;}
inline size_t GlobalSize(HGLOBAL){return 0;}
#define CF_TEXT 1
inline FILE* _wfopen(const wchar_t*,const wchar_t*){return nullptr;}
typedef const char* LPCSTR_; typedef unsigned long* LPDWORD;
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 2
inline HMODULE GetModuleHandleA(const char*){return nullptr;}
inline DWORD GetFileAttributesA(const char*){return INVALID_FILE_ATTRIBUTES;}
inline HMODULE LoadLibraryA(const char*){return nullptr;}
inline void* GetProcAddress(HMODULE,const char*){return nullptr;}
inline BOOL GetModuleHandleExA(DWORD,const void*,HMODULE*){return 0;}
inline DWORD GetModuleFileNameA(HMODULE,char*,DWORD){return 0;}
inline BOOL CreateDirectoryA(const char*,void*){return 0;}
typedef long LONG; typedef unsigned long long* PULONGLONG;
#define _TRUNCATE ((size_t)-1)
struct FILETIME{DWORD dwLowDateTime,dwHighDateTime;};
struct WIN32_FILE_ATTRIBUTE_DATA{DWORD dwFileAttributes;FILETIME ftCreationTime,ftLastAccessTime,ftLastWriteTime;DWORD nFileSizeHigh,nFileSizeLow;};
enum GET_FILEEX_INFO_LEVELS{GetFileExInfoStandard};
inline BOOL GetFileAttributesExW(LPCWSTR,GET_FILEEX_INFO_LEVELS,void*){return 0;}
inline int _wremove(const wchar_t*){return 0;}
inline LONG InterlockedExchange(volatile LONG* t,LONG v){LONG o=*t;*t=v;return o;}
inline LONG InterlockedCompareExchange(volatile LONG* t,LONG v,LONG c){LONG o=*t;if(o==c)*t=v;return o;}
inline int wcsncpy_s(wchar_t* d,size_t n,const wchar_t* s,size_t){wcsncpy(d,s,n);d[n-1]=0;return 0;}
inline int strncpy_s(char* d,size_t n,const char* s,size_t){strncpy(d,s,n);d[n-1]=0;return 0;}
template<size_t N> inline int wcsncpy_s(wchar_t (&d)[N],const wchar_t* s,size_t){return wcsncpy_s(d,N,s,0);}
template<size_t N> inline int strncpy_s(char (&d)[N],const char* s,size_t){return strncpy_s(d,N,s,0);}
inline LONG CompareFileTime(const FILETIME* a,const FILETIME* b){unsigned long long x=((unsigned long long)a->dwHighDateTime<<32)|a->dwLowDateTime,y=((unsigned long long)b->dwHighDateTime<<32)|b->dwLowDateTime;return x<y?-1:x>y;}
struct WIN32_FIND_DATAW{DWORD dwFileAttributes;FILETIME ftLastWriteTime;wchar_t cFileName[MAX_PATH];};
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define FILE_ATTRIBUTE_DIRECTORY 16
inline HANDLE FindFirstFileW(LPCWSTR,WIN32_FIND_DATAW*){return INVALID_HANDLE_VALUE;}
inline BOOL FindNextFileW(HANDLE,WIN32_FIND_DATAW*){return 0;} inline BOOL FindClose(HANDLE){return 1;}
inline void GetSystemTimeAsFileTime(FILETIME* f){f->dwLowDateTime=f->dwHighDateTime=0;}
union ULARGE_INTEGER{struct{DWORD LowPart,HighPart;};unsigned long long QuadPart;};
#define CP_UTF8 65001
inline int WideCharToMultiByte(UINT,DWORD,const wchar_t*,int,char*,int,const char*,BOOL*){return 0;}

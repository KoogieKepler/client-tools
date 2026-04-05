/*==========================================================================;
 *
 *  File:   dxerr9.h
 *  Content:    DirectX Error Library Include File
 *
 *  Compatibility shim: maps dxerr9 (legacy) names to the June 2010
 *  DirectX SDK DxErr.lib which exports the renamed (no "9") functions.
 *
 ****************************************************************************/

#ifndef _DXERR9_H_
#define _DXERR9_H_

#ifdef __cplusplus
extern "C" {
#endif //__cplusplus

//
//  New names exported by DxErr.lib (June 2010 DirectX SDK)
//
const char*  WINAPI DXGetErrorStringA(HRESULT hr);
const WCHAR* WINAPI DXGetErrorStringW(HRESULT hr);

const char*  WINAPI DXGetErrorDescriptionA(HRESULT hr);
const WCHAR* WINAPI DXGetErrorDescriptionW(HRESULT hr);

HRESULT WINAPI DXTraceA( const char* strFile, DWORD dwLine, HRESULT hr, const char* strMsg, BOOL bPopMsgBox );
HRESULT WINAPI DXTraceW( const char* strFile, DWORD dwLine, HRESULT hr, const WCHAR* strMsg, BOOL bPopMsgBox );

#ifdef __cplusplus
}
#endif //__cplusplus

//
//  Compatibility aliases: old "9" names -> new names
//
#define DXGetErrorString9A      DXGetErrorStringA
#define DXGetErrorString9W      DXGetErrorStringW
#define DXGetErrorDescription9A DXGetErrorDescriptionA
#define DXGetErrorDescription9W DXGetErrorDescriptionW

#ifdef UNICODE
#define DXGetErrorString9        DXGetErrorStringW
#define DXGetErrorDescription9   DXGetErrorDescriptionW
#define DXTrace                  DXTraceW
#else
#define DXGetErrorString9        DXGetErrorStringA
#define DXGetErrorDescription9   DXGetErrorDescriptionA
#define DXTrace                  DXTraceA
#endif

//
// Helper macros
//
#if defined(DEBUG) | defined(_DEBUG)
#define DXTRACE_MSG(str)              DXTrace( __FILE__, (DWORD)__LINE__, 0, str, FALSE )
#define DXTRACE_ERR(str,hr)           DXTrace( __FILE__, (DWORD)__LINE__, hr, str, FALSE )
#define DXTRACE_ERR_MSGBOX(str,hr)    DXTrace( __FILE__, (DWORD)__LINE__, hr, str, TRUE )
#else
#define DXTRACE_MSG(str)              (0L)
#define DXTRACE_ERR(str,hr)           (hr)
#define DXTRACE_ERR_MSGBOX(str,hr)    (hr)
#endif

#endif // _DXERR9_H_

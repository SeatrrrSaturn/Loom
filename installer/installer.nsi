; Loom Modular - Windows installer (NSIS / Modern UI 2)
; Build: installer\build_setup.cmd

Unicode true
SetCompressor /SOLID lzma
SetCompressorDictSize 32

!include "MUI2.nsh"
!include "x64.nsh"

!define APPNAME      "Loom Modular"
!define APPVERSION   "1.0.3"
!define PUBLISHER    "Seater Saturn"
!define BUNDLE       "Loom Modular.vst3"
!define STAGEDIR     "D:\work\Loom\build\Loom_artefacts\Release"
!define LICFILE      "D:\work\Loom\LICENSE"
!define REGKEY       "Software\Microsoft\Windows\CurrentVersion\Uninstall\LoomModular"

Name "${APPNAME} ${APPVERSION}"
Caption "${APPNAME} ${APPVERSION} Setup"
BrandingText "${PUBLISHER}"
OutFile "D:\work\Loom\dist\Loom-Modular-Setup.exe"
InstallDir "$PROGRAMFILES64\${APPNAME}"
InstallDirRegKey HKLM "Software\${PUBLISHER}\LoomModular" "InstallDir"
RequestExecutionLevel admin
ShowInstDetails show
ShowUninstDetails show
XPStyle on

VIProductVersion "1.0.3.0"
VIAddVersionKey /LANG=1033 "ProductName"     "${APPNAME}"
VIAddVersionKey /LANG=1033 "CompanyName"     "${PUBLISHER}"
VIAddVersionKey /LANG=1033 "FileDescription" "${APPNAME} ${APPVERSION} Setup"
VIAddVersionKey /LANG=1033 "FileVersion"     "1.0.0.0"
VIAddVersionKey /LANG=1033 "LegalCopyright"  "AGPL-3.0 - Seater Saturn"
VIAddVersionKey /LANG=1033 "Comments"        "Modular synthesiser with a free patch bay, VST3 64-bit + standalone"

!define MUI_ABORTWARNING
!define MUI_ICON   "${NSISDIR}\Contrib\Graphics\Icons\modern-install.ico"
!define MUI_UNICON "${NSISDIR}\Contrib\Graphics\Icons\modern-uninstall.ico"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICFILE}"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"

; ---- install -------------------------------------------------------------
Section "!Loom Modular VST3" SEC_MAIN
  SectionIn RO
  SetRegView 64

  ; VST3 bundle into the system VST3 folder
  SetOutPath "$COMMONFILES64\VST3\${BUNDLE}\Contents\x86_64-win"
  File "${STAGEDIR}\VST3\${BUNDLE}\Contents\x86_64-win\${BUNDLE}"

  SetOutPath "$COMMONFILES64\VST3\${BUNDLE}\Contents"
  File /nonfatal "${STAGEDIR}\VST3\${BUNDLE}\Contents\moduleinfo.json"

  ; standalone application
  SetOutPath "$INSTDIR"
  File "${STAGEDIR}\Standalone\${APPNAME}.exe"

  WriteUninstaller "$INSTDIR\Uninstall.exe"

  CreateDirectory "$SMPROGRAMS\${APPNAME}"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk" "$INSTDIR\${APPNAME}.exe"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\Uninstall.lnk" "$INSTDIR\Uninstall.exe"

  WriteRegStr HKLM "Software\${PUBLISHER}\LoomModular" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "Software\${PUBLISHER}\LoomModular" "Version" "${APPVERSION}"

  WriteRegStr   HKLM "${REGKEY}" "DisplayName"     "${APPNAME} (VST3)"
  WriteRegStr   HKLM "${REGKEY}" "Publisher"       "${PUBLISHER}"
  WriteRegStr   HKLM "${REGKEY}" "DisplayVersion"  "${APPVERSION}"
  WriteRegStr   HKLM "${REGKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr   HKLM "${REGKEY}" "DisplayIcon"     "$INSTDIR\${APPNAME}.exe"
  WriteRegStr   HKLM "${REGKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr   HKLM "${REGKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${REGKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REGKEY}" "NoRepair" 1
SectionEnd

; ---- uninstall -----------------------------------------------------------
Section "Uninstall"
  SetRegView 64

  RMDir /r "$COMMONFILES64\VST3\${BUNDLE}"
  RMDir /r "$INSTDIR"

  Delete "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk"
  Delete "$SMPROGRAMS\${APPNAME}\Uninstall.lnk"
  RMDir "$SMPROGRAMS\${APPNAME}"

  DeleteRegKey HKLM "${REGKEY}"
  DeleteRegKey HKLM "Software\${PUBLISHER}\LoomModular"
SectionEnd

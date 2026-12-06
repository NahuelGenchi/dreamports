; Per-user Windows installer for the Dreamports native launcher.
; Requires no UAC elevation and keeps player profiles/saves untouched on uninstall.
;
; SPDX-License-Identifier: MIT

Unicode True
Name "Dreamports"
OutFile "${OUT_FILE}"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\Dreamports"
InstallDirRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "InstallLocation"
SetCompressor /SOLID lzma
Icon "${ICON_PATH}"
UninstallIcon "${ICON_PATH}"

Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section "Dreamports Launcher"
  SetOutPath "$INSTDIR"
  File "${STAGE_DIR}\dreamports-launcher.exe"
  File "${STAGE_DIR}\SDL3.dll"
  File "${STAGE_DIR}\LICENSE"
  File "${STAGE_DIR}\README.txt"

  WriteUninstaller "$INSTDIR\Uninstall.exe"

  SetShellVarContext current
  CreateDirectory "$SMPROGRAMS\Dreamports"
  CreateShortcut "$SMPROGRAMS\Dreamports\Dreamports.lnk" "$INSTDIR\dreamports-launcher.exe" "" "$INSTDIR\dreamports-launcher.exe" 0
  CreateShortcut "$SMPROGRAMS\Dreamports\Uninstall Dreamports.lnk" "$INSTDIR\Uninstall.exe"

  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "DisplayName" "Dreamports"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "DisplayIcon" "$INSTDIR\dreamports-launcher.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "Publisher" "Dreamports"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "DisplayVersion" "0.1.0"
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports" "NoRepair" 1
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  Delete "$SMPROGRAMS\Dreamports\Dreamports.lnk"
  Delete "$SMPROGRAMS\Dreamports\Uninstall Dreamports.lnk"
  RMDir "$SMPROGRAMS\Dreamports"

  Delete "$INSTDIR\dreamports-launcher.exe"
  Delete "$INSTDIR\SDL3.dll"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\README.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"

  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Dreamports"
SectionEnd

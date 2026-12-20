Unicode true
RequestExecutionLevel user
SetCompressor /SOLID lzma
!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"
!ifndef VERSION
!define VERSION "0.1.0"
!endif
!ifndef PAYLOAD
!error "Define PAYLOAD: runtime-only CMake installation directory"
!endif
!ifndef OUTPUT
!define OUTPUT "BackToNatureReborn-${VERSION}-windows-x64-setup.exe"
!endif
Name "Back To Nature Reborn (PC)"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\BackToNatureReborn"
InstallDirRegKey HKCU "Software\BackToNatureReborn" "InstallDir"
!define MUI_ICON "${PAYLOAD}\hmbtn-native.ico"
!define MUI_UNICON "${PAYLOAD}\hmbtn-native.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchGame
!define MUI_FINISHPAGE_RUN_TEXT "Launch Back To Nature Reborn"
!define MUI_FINISHPAGE_TEXT "Back To Nature Reborn has been installed.$\r$\nExtracted game data is kept in your user folder and is preserved across updates.$\r$\n$\r$\nThe game is a work in progress."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${PAYLOAD}\licenses\CC0.txt"
!insertmacro MUI_PAGE_DIRECTORY
Page custom DiscPage DiscLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
Var DiscPath
Var DiscInput
Function DiscPage
    !insertmacro MUI_HEADER_TEXT "Game data" "Choose your .bin disc image, or import it the first time you start the game."
    nsDialogs::Create 1018
    Pop $0
    ${NSD_CreateLabel} 0 0 100% 42u "This installer contains only the PC game. Select your own US disc image SLUS_011.15 (MODE2/2352). The .bin file is never copied or modified."
    Pop $0
    ${NSD_CreateFileRequest} 0 52u 78% 13u "$DiscPath"
    Pop $DiscInput
    ${NSD_CreateBrowseButton} 80% 51u 20% 15u "Browse..."
    Pop $0
    ${NSD_OnClick} $0 BrowseDisc
    ${NSD_CreateLabel} 0 80u 100% 40u "Optional: leave empty to choose the disc the first time you start the game. No Python, SDL or emulator is needed. Only game resources are extracted; no PS1 executables are installed."
    Pop $0
    nsDialogs::Show
FunctionEnd
Function BrowseDisc
    nsDialogs::SelectFileDialog open "" "PS1 disc image (*.bin)|*.bin"
    Pop $0
    ${If} $0 != ""
        ${NSD_SetText} $DiscInput $0
    ${EndIf}
FunctionEnd
Function DiscLeave
    ${NSD_GetText} $DiscInput $DiscPath
    ${If} $DiscPath != ""
        IfFileExists "$DiscPath" valid
        MessageBox MB_OK|MB_ICONEXCLAMATION "The selected file does not exist."
        Abort
        valid:
    ${EndIf}
FunctionEnd
Function LaunchGame
    Exec '"$INSTDIR\hmbtn_native.exe"'
FunctionEnd
Section "Porte nativo" Main
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    File "${PAYLOAD}\hmbtn_native.exe"
!if /FileExists "${PAYLOAD}/SDL3.dll"
    File "${PAYLOAD}\SDL3.dll"
!endif
    File "${PAYLOAD}\hmbtn-native.ico"
    File "${PAYLOAD}\README.txt"
    File /r "${PAYLOAD}\licenses"
    File "${PAYLOAD}\export-maps.bat"
    File /r "${PAYLOAD}\custom"
    File /r "${PAYLOAD}\custom_areas"
    File /r "${PAYLOAD}\custom_props"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateDirectory "$SMPROGRAMS\Back To Nature Reborn"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Back To Nature Reborn.lnk" "$INSTDIR\hmbtn_native.exe" "" "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Prepare game data.lnk" "$INSTDIR\hmbtn_native.exe" "--setup" "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$DESKTOP\Back To Nature Reborn.lnk" "$INSTDIR\hmbtn_native.exe" "" "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Back To Nature Reborn (Skip Intro).lnk" "$INSTDIR\hmbtn_native.exe" "--skip-intro" "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Test Claire arrival.lnk" "$INSTDIR\hmbtn_native.exe" "--skip-intro --story-test" "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Test Dermaga (new city harbour).lnk" "$INSTDIR\hmbtn_native.exe" "--debug-start --custom-area dermaga" "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Export original sprites.lnk" "$INSTDIR\hmbtn_native.exe" '--dump-sprites "$DESKTOP\BTN-Sprites"' "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Export map previews.lnk" "$INSTDIR\export-maps.bat" "" "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$SMPROGRAMS\Back To Nature Reborn\Export full maps.lnk" "$INSTDIR\hmbtn_native.exe" '--dump-maps "$DESKTOP\BTN-FullMaps"' "$INSTDIR\hmbtn-native.ico"
    CreateShortCut "$DESKTOP\Back To Nature Reborn (Skip Intro).lnk" "$INSTDIR\hmbtn_native.exe" "--skip-intro" "$INSTDIR\hmbtn-native.ico"
    WriteRegStr HKCU "Software\BackToNatureReborn" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BackToNatureReborn" "DisplayName" "Back To Nature Reborn (PC)"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BackToNatureReborn" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BackToNatureReborn" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BackToNatureReborn" "DisplayIcon" "$INSTDIR\hmbtn-native.ico"
    ${If} $DiscPath != ""
        DetailPrint "Extracting game resources..."
        ExecWait '"$INSTDIR\hmbtn_native.exe" --import-bin "$DiscPath"' $0
        ${If} $0 != 0
            MessageBox MB_OK|MB_ICONINFORMATION "The game was installed, but the disc import did not finish (or data already exists). Existing data was kept. Start the game to check or prepare the resources."
        ${EndIf}
    ${EndIf}
SectionEnd
Section "Uninstall"
    SetShellVarContext current
    Delete "$DESKTOP\Back To Nature Reborn.lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Back To Nature Reborn.lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Export original sprites.lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Export map previews.lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Export full maps.lnk"
    Delete "$INSTDIR\export-maps.bat"
    Delete "$DESKTOP\Back To Nature Reborn (Skip Intro).lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Back To Nature Reborn (Skip Intro).lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Test Claire arrival.lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Test Dermaga (new city harbour).lnk"
    Delete "$SMPROGRAMS\Back To Nature Reborn\Prepare game data.lnk"
    RMDir "$SMPROGRAMS\Back To Nature Reborn"
    Delete "$INSTDIR\hmbtn_native.exe"
    Delete "$INSTDIR\SDL3.dll"
    Delete "$INSTDIR\hmbtn-native.ico"
    Delete "$INSTDIR\README.txt"
    Delete "$INSTDIR\licenses\CC0.txt"
    Delete "$INSTDIR\licenses\SDL3.txt"
    Delete "$INSTDIR\licenses\MenuFont-OFL.txt"
    RMDir "$INSTDIR\licenses"
    RMDir /r "$INSTDIR\custom"
    RMDir /r "$INSTDIR\custom_areas"
    RMDir /r "$INSTDIR\custom_props"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "Software\BackToNatureReborn"
    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BackToNatureReborn"
    ; User resources/saves are outside INSTDIR. Never delete them here.
SectionEnd

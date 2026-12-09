; ============================================================================
;  BinEasyTier Windows 安装程序（NSIS 3 / MUI2）
;
;  功能：
;    1. 图形化安装向导（欢迎 / 许可协议 / 组件 / 安装目录 / 进度 / 完成）
;    2. 写入注册表（应用信息、App Paths、控制面板"程序和功能"卸载项）
;    3. 创建桌面快捷方式 + 开始菜单项
;    4. 注册并启动 bineasytier-daemon 后台服务；卸载时先停服务再删文件
;
;  编译（makensis 需在 PATH 中）：
;    makensis /DAPP_VERSION=1.0.0 package.nsi
;  可选宏：SRC_DIR（待打包目录）、OUT_DIR（输出目录）
; ============================================================================

Unicode true

; ---------------------------------------------------------------- 基本信息 ---
!define APP_NAME      "BinEasyTier"
!define APP_PUBLISHER "Myqfeng"
!define APP_URL       "https://bineasytier.cn"
!define APP_EXE       "BinEasyTier.exe"
!define DAEMON_EXE    "bineasytier-daemon.exe"
!define UNINST_EXE    "Uninstall.exe"
!define APP_REGKEY    "Software\${APP_NAME}"
!define UNINST_REGKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_NAME}"

!ifndef APP_VERSION
  !define APP_VERSION "1.2.2"
!endif

; 待打包目录：默认取工作区根目录下的 stage-ui
!ifndef SRC_DIR
  !define SRC_DIR "${__FILEDIR__}\..\..\..\stage-ui"
!endif
!ifndef OUT_DIR
  !define OUT_DIR "${__FILEDIR__}\..\..\..\dist"
!endif

!define APP_ICON     "${__FILEDIR__}\..\..\assets\favicon\bineasytier.ico"
!define LICENSE_FILE "${__FILEDIR__}\..\..\LICENSE"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "${OUT_DIR}\bineasytier_v${APP_VERSION}_windows_amd64_setup.exe"
InstallDir "$PROGRAMFILES64\${APP_NAME}"
InstallDirRegKey HKLM "${APP_REGKEY}" "InstallDir"
RequestExecutionLevel admin
AllowRootDirInstall false
XPStyle on

SetCompressor /SOLID lzma
SetCompressorDictSize 64
BrandingText "${APP_NAME} ${APP_VERSION}  |  ${APP_PUBLISHER}"
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey "ProductName"     "${APP_NAME}"
VIAddVersionKey "CompanyName"     "${APP_PUBLISHER}"
VIAddVersionKey "FileDescription" "${APP_NAME} 安装程序"
VIAddVersionKey "FileVersion"     "${APP_VERSION}.0"
VIAddVersionKey "ProductVersion"  "${APP_VERSION}"
VIAddVersionKey "LegalCopyright"  "Copyright (C) 2025 ${APP_PUBLISHER}"
VIAddVersionKey "OriginalFilename" "bineasytier_v${APP_VERSION}_windows_amd64_setup.exe"

; ------------------------------------------------------------------- 界面 ---
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "x64.nsh"

!define MUI_ICON   "${APP_ICON}"
!define MUI_UNICON "${APP_ICON}"
!define MUI_ABORTWARNING

!define MUI_WELCOMEPAGE_TITLE "$(WELCOME_TITLE)"
!define MUI_WELCOMEPAGE_TEXT  "$(WELCOME_TEXT)"
!define MUI_FINISHPAGE_TITLE    "$(FINISH_TITLE)"
!define MUI_FINISHPAGE_TEXT     "$(FINISH_TEXT)"
!define MUI_FINISHPAGE_RUN      "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "$(FINISH_RUN)"
!define MUI_FINISHPAGE_NOREBOOTSUPPORT

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICENSE_FILE}"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "TradChinese"

; --------------------------------------------------------------- 多语言串 ---
LangString WELCOME_TITLE     ${LANG_SIMPCHINESE} "欢迎安装 ${APP_NAME} ${APP_VERSION}"
LangString WELCOME_TITLE     ${LANG_ENGLISH}     "Welcome to ${APP_NAME} ${APP_VERSION}"
LangString WELCOME_TITLE     ${LANG_TRADCHINESE} "歡迎安裝 ${APP_NAME} ${APP_VERSION}"

LangString WELCOME_TEXT      ${LANG_SIMPCHINESE} "安装程序将在您的计算机上安装 ${APP_NAME} ${APP_VERSION}。$\r$\n$\r$\n${APP_NAME} 是一个基于 EasyTier 的图形化组网客户端，支持多节点互联、跨平台组网与图形化配置管理。$\r$\n$\r$\n安装过程将写入注册表、创建桌面快捷方式，并注册后台守护服务。$\r$\n$\r$\n点击「下一步」继续。"
LangString WELCOME_TEXT      ${LANG_ENGLISH}     "Setup will install ${APP_NAME} ${APP_VERSION} on your computer.$\r$\n$\r$\n${APP_NAME} is a graphical EasyTier networking client with multi-node interconnection and visual configuration management.$\r$\n$\r$\nSetup will write registry entries, create desktop shortcuts and register the background daemon service.$\r$\n$\r$\nClick Next to continue."
LangString WELCOME_TEXT      ${LANG_TRADCHINESE} "安裝程式將在您的電腦上安裝 ${APP_NAME} ${APP_VERSION}。$\r$\n$\r$\n${APP_NAME} 是一個基於 EasyTier 的圖形化組網用戶端，支援多節點互聯與圖形化設定管理。$\r$\n$\r$\n安裝過程將寫入登錄檔、建立桌面捷徑，並註冊背景守護服務。$\r$\n$\r$\n點擊「下一步」繼續。"

LangString FINISH_TITLE      ${LANG_SIMPCHINESE} "安装完成"
LangString FINISH_TITLE      ${LANG_ENGLISH}     "Installation complete"
LangString FINISH_TITLE      ${LANG_TRADCHINESE} "安裝完成"

LangString FINISH_TEXT       ${LANG_SIMPCHINESE} "${APP_NAME} 已安装到：$\r$\n$INSTDIR$\r$\n$\r$\n后台守护服务已注册并启动。桌面快捷方式与开始菜单项已创建，可从控制面板「程序和功能」中卸载。"
LangString FINISH_TEXT       ${LANG_ENGLISH}     "${APP_NAME} has been installed to:$\r$\n$INSTDIR$\r$\n$\r$\nThe background daemon service has been registered and started. Desktop and Start menu shortcuts have been created."
LangString FINISH_TEXT       ${LANG_TRADCHINESE} "${APP_NAME} 已安裝到：$\r$\n$INSTDIR$\r$\n$\r$\n背景守護服務已註冊並啟動。桌面捷徑與開始選單項目已建立。"

LangString FINISH_RUN        ${LANG_SIMPCHINESE} "立即运行 ${APP_NAME}"
LangString FINISH_RUN        ${LANG_ENGLISH}     "Launch ${APP_NAME} now"
LangString FINISH_RUN        ${LANG_TRADCHINESE} "立即執行 ${APP_NAME}"

LangString SEC_MAIN          ${LANG_SIMPCHINESE} "${APP_NAME} 主程序"
LangString SEC_MAIN          ${LANG_ENGLISH}     "${APP_NAME} application"
LangString SEC_MAIN          ${LANG_TRADCHINESE} "${APP_NAME} 主程式"

LangString SEC_MAIN_DESC     ${LANG_SIMPCHINESE} "安装 ${APP_NAME} 主程序、Qt 运行库、网络驱动与后台守护服务（必需）。"
LangString SEC_MAIN_DESC     ${LANG_ENGLISH}     "Install the ${APP_NAME} application, Qt runtime, network driver and background daemon service (required)."
LangString SEC_MAIN_DESC     ${LANG_TRADCHINESE} "安裝 ${APP_NAME} 主程式、Qt 執行階段、網路驅動與背景守護服務（必要）。"

LangString SEC_DESKTOP       ${LANG_SIMPCHINESE} "创建桌面快捷方式"
LangString SEC_DESKTOP       ${LANG_ENGLISH}     "Create a desktop shortcut"
LangString SEC_DESKTOP       ${LANG_TRADCHINESE} "建立桌面捷徑"

LangString SEC_DESKTOP_DESC  ${LANG_SIMPCHINESE} "在桌面上创建 ${APP_NAME} 的启动快捷方式。"
LangString SEC_DESKTOP_DESC  ${LANG_ENGLISH}     "Create a ${APP_NAME} shortcut on your desktop."
LangString SEC_DESKTOP_DESC  ${LANG_TRADCHINESE} "在桌面上建立 ${APP_NAME} 的啟動捷徑。"

LangString UNINST_NAME       ${LANG_SIMPCHINESE} "卸载 ${APP_NAME}"
LangString UNINST_NAME       ${LANG_ENGLISH}     "Uninstall ${APP_NAME}"
LangString UNINST_NAME       ${LANG_TRADCHINESE} "解除安裝 ${APP_NAME}"

LangString MSG_CLOSE_APP     ${LANG_SIMPCHINESE} "正在关闭已运行的 ${APP_NAME}…"
LangString MSG_CLOSE_APP     ${LANG_ENGLISH}     "Closing running ${APP_NAME} instances..."
LangString MSG_CLOSE_APP     ${LANG_TRADCHINESE} "正在關閉已執行的 ${APP_NAME}…"

LangString MSG_STOP_OLD      ${LANG_SIMPCHINESE} "正在停止旧版本守护服务…"
LangString MSG_STOP_OLD      ${LANG_ENGLISH}     "Stopping previous daemon service..."
LangString MSG_STOP_OLD      ${LANG_TRADCHINESE} "正在停止舊版守護服務…"

LangString MSG_COPY_FILES    ${LANG_SIMPCHINESE} "正在复制程序文件…"
LangString MSG_COPY_FILES    ${LANG_ENGLISH}     "Copying program files..."
LangString MSG_COPY_FILES    ${LANG_TRADCHINESE} "正在複製程式檔案…"

LangString MSG_REGISTRY      ${LANG_SIMPCHINESE} "正在写入注册表…"
LangString MSG_REGISTRY      ${LANG_ENGLISH}     "Writing registry entries..."
LangString MSG_REGISTRY      ${LANG_TRADCHINESE} "正在寫入登錄檔…"

LangString MSG_SHORTCUT      ${LANG_SIMPCHINESE} "正在创建快捷方式…"
LangString MSG_SHORTCUT      ${LANG_ENGLISH}     "Creating shortcuts..."
LangString MSG_SHORTCUT      ${LANG_TRADCHINESE} "正在建立捷徑…"

LangString MSG_INSTALL_SVC   ${LANG_SIMPCHINESE} "正在注册后台守护服务…"
LangString MSG_INSTALL_SVC   ${LANG_ENGLISH}     "Registering background daemon service..."
LangString MSG_INSTALL_SVC   ${LANG_TRADCHINESE} "正在註冊背景守護服務…"

LangString MSG_START_SVC     ${LANG_SIMPCHINESE} "正在启动后台守护服务…"
LangString MSG_START_SVC     ${LANG_ENGLISH}     "Starting background daemon service..."
LangString MSG_START_SVC     ${LANG_TRADCHINESE} "正在啟動背景守護服務…"

LangString MSG_UNINST_SVC    ${LANG_SIMPCHINESE} "正在停止并移除后台守护服务…"
LangString MSG_UNINST_SVC    ${LANG_ENGLISH}     "Stopping and removing background daemon service..."
LangString MSG_UNINST_SVC    ${LANG_TRADCHINESE} "正在停止並移除背景守護服務…"

; ------------------------------------------------------------------ 安装段 ---
Section "$(SEC_MAIN)" SEC_MAIN
  SectionIn RO
  SetShellVarContext all
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}
  SetOverwrite on

  ; 关闭正在运行的主程序，避免文件占用
  DetailPrint "$(MSG_CLOSE_APP)"
  nsExec::ExecToLog 'taskkill /IM "${APP_EXE}"'
  Pop $0
  Sleep 500

  ; 升级场景：先停止并移除旧服务，释放 bineasytier-daemon.exe 占用
  ${If} ${FileExists} "$INSTDIR\${DAEMON_EXE}"
    DetailPrint "$(MSG_STOP_OLD)"
    nsExec::ExecToLog '"$INSTDIR\${DAEMON_EXE}" --stop'
    Pop $0
    nsExec::ExecToLog '"$INSTDIR\${DAEMON_EXE}" --uninstall'
    Pop $0
    Sleep 1000
  ${EndIf}

  ; 复制程序文件（含子目录与运行库）
  DetailPrint "$(MSG_COPY_FILES)"
  SetOutPath "$INSTDIR"
  File /r "${SRC_DIR}\*.*"

  ; 生成卸载程序
  WriteUninstaller "$INSTDIR\${UNINST_EXE}"

  ; ---------------- 注册表 ----------------
  DetailPrint "$(MSG_REGISTRY)"
  WriteRegStr HKLM "${APP_REGKEY}" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${APP_REGKEY}" "Version"    "${APP_VERSION}"
  WriteRegStr HKLM "${APP_REGKEY}" "Publisher"  "${APP_PUBLISHER}"

  ; 允许 Win+R / 其他程序直接以 BinEasyTier.exe 启动
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\App Paths\${APP_EXE}" ""     "$INSTDIR\${APP_EXE}"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\App Paths\${APP_EXE}" "Path" "$INSTDIR"

  ; 控制面板 → 程序和功能
  WriteRegStr HKLM "${UNINST_REGKEY}" "DisplayName"     "${APP_NAME}"
  WriteRegStr HKLM "${UNINST_REGKEY}" "DisplayVersion"  "${APP_VERSION}"
  WriteRegStr HKLM "${UNINST_REGKEY}" "DisplayIcon"     "$INSTDIR\${APP_EXE}"
  WriteRegStr HKLM "${UNINST_REGKEY}" "Publisher"       "${APP_PUBLISHER}"
  WriteRegStr HKLM "${UNINST_REGKEY}" "URLInfoAbout"    "${APP_URL}"
  WriteRegStr HKLM "${UNINST_REGKEY}" "HelpLink"        "${APP_URL}"
  WriteRegStr HKLM "${UNINST_REGKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINST_REGKEY}" "UninstallString" '"$INSTDIR\${UNINST_EXE}"'
  WriteRegStr HKLM "${UNINST_REGKEY}" "QuietUninstallString" '"$INSTDIR\${UNINST_EXE}" /S'
  WriteRegDWORD HKLM "${UNINST_REGKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_REGKEY}" "NoRepair" 1

  ; 安装体积（KB → 十六进制 DWORD）
  ${GetSize} "$INSTDIR" "/S=0K" $1 $2 $3
  IntFmt $1 "0x%08X" $1
  WriteRegDWORD HKLM "${UNINST_REGKEY}" "EstimatedSize" "$1"

  ; ---------------- 开始菜单 ----------------
  DetailPrint "$(MSG_SHORTCUT)"
  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortCut "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk"        "$INSTDIR\${APP_EXE}"   "" "$INSTDIR\${APP_EXE}" 0
  CreateShortCut "$SMPROGRAMS\${APP_NAME}\$(UNINST_NAME).lnk"     "$INSTDIR\${UNINST_EXE}" "" "$INSTDIR\${UNINST_EXE}" 0

  ; ---------------- 守护服务 ----------------
  ${If} ${FileExists} "$INSTDIR\${DAEMON_EXE}"
    DetailPrint "$(MSG_INSTALL_SVC)"
    nsExec::ExecToLog '"$INSTDIR\${DAEMON_EXE}" --install'
    Pop $0
    DetailPrint "$(MSG_START_SVC)"
    nsExec::ExecToLog '"$INSTDIR\${DAEMON_EXE}" --start'
    Pop $0
  ${EndIf}
SectionEnd

Section "$(SEC_DESKTOP)" SEC_DESKTOP
  SetShellVarContext all
  CreateShortCut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

; ---------------------------------------------------------- 组件页描述文字 ---
!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_MAIN}    $(SEC_MAIN_DESC)
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_DESKTOP} $(SEC_DESKTOP_DESC)
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; ------------------------------------------------------------------ 卸载段 ---
Section "Uninstall"
  SetShellVarContext all
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}

  ; 关闭主程序，避免占用
  nsExec::ExecToLog 'taskkill /IM "${APP_EXE}"'
  Pop $0
  Sleep 500

  ; 停服务必须在删除文件之前，否则 bineasytier-daemon.exe 被占用
  DetailPrint "$(MSG_UNINST_SVC)"
  ${If} ${FileExists} "$INSTDIR\${DAEMON_EXE}"
    nsExec::ExecToLog '"$INSTDIR\${DAEMON_EXE}" --stop'
    Pop $0
    nsExec::ExecToLog '"$INSTDIR\${DAEMON_EXE}" --uninstall'
    Pop $1

    ; 服务停止到服务项移除之间存在时序延迟，失败时重试一次
    ${If} $1 != "0"
      Sleep 2000
      nsExec::ExecToLog '"$INSTDIR\${DAEMON_EXE}" --uninstall'
      Pop $1
    ${EndIf}
    Sleep 1000
  ${EndIf}

  ; 快捷方式
  Delete "$SMPROGRAMS\${APP_NAME}\*.lnk"
  RMDir  "$SMPROGRAMS\${APP_NAME}"
  Delete "$DESKTOP\${APP_NAME}.lnk"

  ; 注册表
  DeleteRegKey HKLM "${UNINST_REGKEY}"
  DeleteRegKey HKLM "${APP_REGKEY}"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\App Paths\${APP_EXE}"

  ; 用户配置目录（AskUser：保留用户数据，此处不删除）
  ; 如需彻底清理，可自行删除 %APPDATA%\${APP_NAME}

  ; 安装目录（带安全检查，避免误删）
  ${If} $INSTDIR != ""
  ${AndIf} $INSTDIR != "C:\"
  ${AndIf} $INSTDIR != "$PROGRAMFILES64"
  ${AndIf} $INSTDIR != "$PROGRAMFILES"
    RMDir /r "$INSTDIR"
  ${EndIf}
SectionEnd

; ------------------------------------------------------------------ 初始化 ---
Function .onInit
  ; 仅支持 64 位 Windows
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP|MB_OK "$(SEC_MAIN)$\r$\n$\r$\nBinEasyTier 仅支持 64 位 Windows 10 / 11。"
    Abort
  ${EndIf}

  ; 已安装则提示卸载旧版本（同一 AppId 目录）
  ReadRegStr $0 HKLM "${APP_REGKEY}" "Version"
  ${If} $0 != ""
    ReadRegStr $1 HKLM "${APP_REGKEY}" "InstallDir"
    ${If} $1 != ""
      StrCpy $INSTDIR $1
    ${EndIf}
  ${EndIf}
FunctionEnd

Function un.onInit
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}
FunctionEnd

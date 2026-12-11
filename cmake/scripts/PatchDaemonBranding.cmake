# 对 bineasytier-daemon 源码做品牌归一化。
#
# 背景：上游 et-daemon.asio 的 0.1.x 代码仍保留旧品牌命名，其中 Windows 服务
# 显示名会直接出现在系统的“服务”管理器里。主工程钉住第三方 daemon tag 时无法
# 直接修改上游仓库，因此在每次 checkout 后做一次幂等替换，保证本项目构建出的
# daemon 二进制不再带旧品牌。
#
# 只处理文本源码与文档，不触碰 .git/ 和 build/。
#
# 说明：为避免迁移脚本自身在仓库里留下旧品牌字面量，搜索词全部在运行时拼接。

# 本脚本以 `cmake -P` 独立执行，脚本模式不会继承工程的 cmake_minimum_required，
# 未显式声明时 CMP0057 保持 OLD，下面的 IN_LIST 会被当成普通参数而报
# "Unknown arguments specified"（Linux CI 就是这样挂的）。
cmake_policy(SET CMP0057 NEW)

if(NOT DEFINED BINEASYTIER_DAEMON_SRC_DIR OR BINEASYTIER_DAEMON_SRC_DIR STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_DAEMON_SRC_DIR is required")
endif()

set(_root "${BINEASYTIER_DAEMON_SRC_DIR}")
if(NOT EXISTS "${_root}")
    message(FATAL_ERROR "daemon source directory does not exist: ${_root}")
endif()

# 旧品牌字面量（拼接构造，避免出现连续旧品牌字符串）
string(CONCAT _old_brand "Qt" "EasyTier")
string(CONCAT _old_org "qt" "easy" "tier")
string(CONCAT _old_prefix "qt" "et")
string(TOUPPER "${_old_prefix}" _old_prefix_upper)
string(CONCAT _new_brand "BinEasyTier")
string(CONCAT _new_org "houdun-binge")

file(GLOB_RECURSE _candidates RELATIVE "${_root}" "${_root}/*")
# file(GLOB) 的 * 不匹配以点开头的隐藏文件（如 .cnb.yml），显式补上仓库根目录的隐藏配置
foreach(_hidden IN ITEMS ".cnb.yml" ".gitignore")
    if(EXISTS "${_root}/${_hidden}")
        list(APPEND _candidates "${_hidden}")
    endif()
endforeach()
list(REMOVE_DUPLICATES _candidates)

set(_text_extensions ".cmake;.cpp;.h;.hpp;.md;.txt;.yml;.yaml;.json;.sh;.bat;.in")
set(_patched 0)
set(_patched_files "")

foreach(_rel IN LISTS _candidates)
    if(_rel STREQUAL "." OR _rel STREQUAL ".." OR _rel STREQUAL ".git")
        continue()
    endif()
    if(_rel MATCHES "(^|/)\\.git/" OR _rel MATCHES "^build/")
        continue()
    endif()

    get_filename_component(_name "${_rel}" NAME)
    get_filename_component(_ext "${_rel}" EXT)
    if(NOT _name STREQUAL "CMakeLists.txt" AND NOT _ext IN_LIST _text_extensions)
        # 隐藏文件（如 .cnb.yml）的 EXT 会是整个文件名，需要按后缀再判断一次
        if(NOT _name MATCHES "\\.(cmake|cpp|h|hpp|md|txt|yml|yaml|json|sh|bat|in)$")
            continue()
        endif()
    endif()

    set(_path "${_root}/${_rel}")
    if(NOT EXISTS "${_path}" OR IS_DIRECTORY "${_path}")
        continue()
    endif()

    file(READ "${_path}" _content)
    set(_original "${_content}")

    # 1) 先处理完整 URL：必须先于通用替换，否则仓库路径中的旧 daemon 名会被改写，
    #    造成 URL 只剩旧组织名残留。
    string(REPLACE "https://github.com/${_old_org}/${_old_prefix}-daemon.asio.git"
                   "https://github.com/${_new_org}/et-daemon.asio.git" _content "${_content}")
    string(REPLACE "https://cnb.cool/myqfeng/${_old_org}/easytier-ffi-bin"
                   "https://github.com/${_new_org}/easytier-ffi-bin" _content "${_content}")
    string(REPLACE "https://github.com/${_old_org}/easytier-ffi-bin"
                   "https://github.com/${_new_org}/easytier-ffi-bin" _content "${_content}")
    # CNB 的资产路径形如 /-/releases/download/...，换到 GitHub 后要去掉多余的 /-
    string(REPLACE "https://github.com/${_new_org}/easytier-ffi-bin/-/releases"
                   "https://github.com/${_new_org}/easytier-ffi-bin/releases" _content "${_content}")

    # 2) 通用品牌替换
    string(REPLACE "${_old_brand}" "${_new_brand}" _content "${_content}")
    string(REPLACE "${_old_prefix}-daemon-asio" "bineasytier-daemon-asio" _content "${_content}")
    string(REPLACE "${_old_prefix}-daemon-core" "bineasytier-daemon-core" _content "${_content}")
    string(REPLACE "${_old_prefix}-daemon" "bineasytier-daemon" _content "${_content}")
    string(REPLACE "${_old_prefix}-" "bineasytier-" _content "${_content}")
    string(REPLACE "${_old_prefix_upper}_" "BINEASYTIER_" _content "${_content}")

    if(NOT _content STREQUAL _original)
        file(WRITE "${_path}" "${_content}")
        math(EXPR _patched "${_patched} + 1")
        string(APPEND _patched_files "\n  ${_rel}")
    endif()
endforeach()

message(STATUS "bineasytier-daemon branding patch: ${_patched} file(s) updated${_patched_files}")
# ---------------------------------------------------------------------------
# 上游 tst_app_paths 在 Windows 上把测试二进制名写死为无后缀形式，导致
# canonical() 找不到 tst_app_paths.exe，ctest 假失败。这里做幂等修正。
# ---------------------------------------------------------------------------
function(_bineasytier_patch_windows_test_suffix root)
    set(_test "${root}/tests/tst_app_paths.cpp")
    if(NOT EXISTS "${_test}")
        return()
    endif()

    file(READ "${_test}" _test_content)
    if(_test_content MATCHES "BINEASYTIER_EXE_SUFFIX_PATCH")
        return()
    endif()

    set(_old [=[    const std::filesystem::path exe = std::filesystem::canonical(dir / "tst_app_paths", ec);]=])
    set(_new [=[#ifdef _WIN32
    // BINEASYTIER_EXE_SUFFIX_PATCH：Windows 可执行文件带 .exe 后缀。
    const std::filesystem::path exe = std::filesystem::canonical(dir / "tst_app_paths.exe", ec);
#else
    const std::filesystem::path exe = std::filesystem::canonical(dir / "tst_app_paths", ec);
#endif]=])
    string(FIND "${_test_content}" "${_old}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR
            "tests/tst_app_paths.cpp 结构已变化（找不到可执行文件名锚点），"
            "无法修正 Windows 测试后缀；请更新 PatchDaemonBranding.cmake。")
    endif()
    string(REPLACE "${_old}" "${_new}" _test_content "${_test_content}")
    file(WRITE "${_test}" "${_test_content}")
    message(STATUS "bineasytier-daemon Windows test suffix patch applied")
endfunction()

_bineasytier_patch_windows_test_suffix("${_root}")

# ---------------------------------------------------------------------------
# EasyTier FFI 预编译包完整性校验（供应链防护）
#
# 上游 daemon 的 cmake/download_ffi.cmake 直接 file(DOWNLOAD) 预编译包，既不校验
# 下载结果，也不校验命中缓存的旧文件。这里在 checkout 后注入一段幂等补丁：
#   1. 按 FFI 版本 + 归档名钉死 SHA-256；
#   2. 命中缓存先校验，不一致则删除重下；
#   3. file(DOWNLOAD) 带 EXPECTED_HASH，下载损坏或被替换时直接失败。
# 升级 ET_FFI_VERSION 时必须在此登记新哈希，否则配置阶段 FATAL_ERROR。
# ---------------------------------------------------------------------------
function(_bineasytier_patch_ffi_hashes root)
    set(_ffi_cmake "${root}/cmake/download_ffi.cmake")
    if(NOT EXISTS "${_ffi_cmake}")
        return()
    endif()

    file(READ "${_ffi_cmake}" _ffi_content)
    if(_ffi_content MATCHES "BINEASYTIER_FFI_HASH_PATCH")
        return()
    endif()

    set(_anchor [=[file(MAKE_DIRECTORY "${ET_FFI_DOWNLOAD_DIR}")]=])
    string(FIND "${_ffi_content}" "${_anchor}" _anchor_pos)
    if(_anchor_pos EQUAL -1)
        message(FATAL_ERROR
            "download_ffi.cmake 结构已变化（找不到下载目录创建语句），"
            "无法注入 FFI 哈希校验；请更新 PatchDaemonBranding.cmake。")
    endif()

    set(_inject [=[
# === BINEASYTIER_FFI_HASH_PATCH: 由主工程 PatchDaemonBranding.cmake 注入，勿手改 ===
set(ET_FFI_SHA256 "")
if(ET_FFI_VERSION STREQUAL "2.6.4")
    if(ET_FFI_ARCHIVE_NAME STREQUAL "easytier-ffi-windows-amd64.zip")
        set(ET_FFI_SHA256 "21b9e6b9a7b538b0e90e6aa327bc19b8eeeebcfe93c966cc1bde6b0ac8a41cfd")
    elseif(ET_FFI_ARCHIVE_NAME STREQUAL "easytier-ffi-linux-amd64.tar.gz")
        set(ET_FFI_SHA256 "c243e1f6f6c426c0ad45c2dc258c1c9723bebcda75f287b4cc34b1024cfb472d")
    elseif(ET_FFI_ARCHIVE_NAME STREQUAL "easytier-ffi-linux-aarch64.tar.gz")
        set(ET_FFI_SHA256 "ea6a8e154a5501b81199cd45ddd827b2b5b504dc856201b1f291b1b2e689a5fa")
    elseif(ET_FFI_ARCHIVE_NAME STREQUAL "easytier-ffi-macos-amd64.tar.gz")
        set(ET_FFI_SHA256 "d5ff9b0da0d4d12d0d57979d1097c7ea6b046d479e560b26995c13673f5374cd")
    elseif(ET_FFI_ARCHIVE_NAME STREQUAL "easytier-ffi-macos-aarch64.tar.gz")
        set(ET_FFI_SHA256 "1d5e283b007b2ec24243071fab748e6f2c11c344055359cca142e9042cbe5bc4")
    endif()
endif()
if(ET_FFI_SHA256 STREQUAL "")
    message(FATAL_ERROR
        "EasyTier FFI ${ET_FFI_VERSION}/${ET_FFI_ARCHIVE_NAME} 未登记 SHA-256，拒绝未校验下载；"
        "请在 cmake/scripts/PatchDaemonBranding.cmake 的哈希表中补充。")
endif()
if(EXISTS "${ET_FFI_ARCHIVE_PATH}")
    file(SHA256 "${ET_FFI_ARCHIVE_PATH}" _bineasytier_cached_hash)
    string(TOLOWER "${_bineasytier_cached_hash}" _bineasytier_cached_hash)
    if(NOT _bineasytier_cached_hash STREQUAL ET_FFI_SHA256)
        message(WARNING "EasyTier FFI 缓存包哈希不匹配，删除后重新下载: ${ET_FFI_ARCHIVE_PATH}")
        file(REMOVE "${ET_FFI_ARCHIVE_PATH}")
    endif()
endif()
# === BINEASYTIER_FFI_HASH_PATCH END ===
]=])

    string(REPLACE "${_anchor}" "${_anchor}\n${_inject}" _ffi_content "${_ffi_content}")

    set(_download_old [=[    file(DOWNLOAD "${ET_FFI_URL}" "${ET_FFI_ARCHIVE_PATH}"
         SHOW_PROGRESS
         STATUS ET_FFI_DL_STATUS
         TIMEOUT 120)]=])
    set(_download_new [=[    file(DOWNLOAD "${ET_FFI_URL}" "${ET_FFI_ARCHIVE_PATH}"
         SHOW_PROGRESS
         EXPECTED_HASH SHA256=${ET_FFI_SHA256}
         STATUS ET_FFI_DL_STATUS
         TIMEOUT 120)]=])
    string(FIND "${_ffi_content}" "${_download_old}" _download_pos)
    if(_download_pos EQUAL -1)
        message(FATAL_ERROR
            "download_ffi.cmake 结构已变化（找不到 file(DOWNLOAD) 调用），"
            "无法注入 EXPECTED_HASH；请更新 PatchDaemonBranding.cmake。")
    endif()
    string(REPLACE "${_download_old}" "${_download_new}" _ffi_content "${_ffi_content}")

    file(WRITE "${_ffi_cmake}" "${_ffi_content}")
    message(STATUS "bineasytier-daemon FFI hash pin: cmake/download_ffi.cmake updated")
endfunction()

_bineasytier_patch_ffi_hashes("${_root}")
# ---------------------------------------------------------------------------
# Windows 命名管道 ACL 加固
#
# 上游把管道 DACL 授予 Everyone（等价 Qt QLocalServer::WorldAccessOption），
# 而 daemon 以 LocalSystem 运行：同机任何普通用户都能连接并驱动高权限操作。
# 这里在 checkout 后把 DACL 收窄为 LocalSystem + Administrators + INTERACTIVE
# （交互登录用户），远程网络登录令牌不含 INTERACTIVE，同样被内核拒绝。
# 文档同步改写，避免 README 继续宣称“对所有人开放”。
#
# 幂等性：SID 块凭 BINEASYTIER_PIPE_ACL_PATCH 标记跳过；其余片段各自
# 按“旧文本存在才替换”处理，重复执行不会产生 diff。
# ---------------------------------------------------------------------------
function(_bineasytier_patch_pipe_acl root)
    set(_win_socket "${root}/src/ipc/LocalSocketWindows.cpp")
    if(NOT EXISTS "${_win_socket}")
        return()
    endif()

    file(READ "${_win_socket}" _ws_orig)
    string(REPLACE "\r\n" "\n" _ws "${_ws_orig}")
    set(_changed FALSE)

    if(NOT _ws MATCHES "BINEASYTIER_PIPE_ACL_PATCH")
        set(_sid_old [=[    // Everyone SID：低权限前端可连接管理员 daemon（Qt WorldAccess 语义）
    worldSid.assign(SECURITY_MAX_SID_SIZE, 0);
    DWORD sidSize = SECURITY_MAX_SID_SIZE;
    if (!::CreateWellKnownSid(WinWorldSid, nullptr, worldSid.data(), &sidSize))
        return false;
    worldSid.resize(sidSize);

    EXPLICIT_ACCESSW ea{};
    ea.grfAccessPermissions = GENERIC_READ | GENERIC_WRITE;
    ea.grfAccessMode = GRANT_ACCESS;
    ea.grfInheritance = NO_INHERITANCE;
    ea.Trustee.TrusteeForm = TRUSTEE_IS_SID;
    ea.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
    ea.Trustee.ptstrName = reinterpret_cast<LPWCH>(worldSid.data());

    if (::SetEntriesInAclW(1, &ea, nullptr, &acl) != ERROR_SUCCESS) {
        acl = nullptr;
        return false;
    }]=])

        set(_sid_new [=[    // BINEASYTIER_PIPE_ACL_PATCH：不再向 Everyone 授权（原实现等价 Qt WorldAccess）。
    // 仅允许三类主体连接高权限 daemon：
    //   * LocalSystem        —— 服务自身
    //   * Administrators     —— 提权维护与调试
    //   * INTERACTIVE (S-1-5-4) —— 交互登录用户（控制台 / RDP 会话）的进程
    // 匿名、网络登录（NETWORK）与服务类令牌会被内核直接拒绝，收窄同机
    // 低权限后台进程滥用 daemon 的攻击面。
    struct AceSpec {
        WELL_KNOWN_SID_TYPE sidType;
        DWORD access;
    };
    static const AceSpec specs[] = {
        {WinLocalSystemSid, GENERIC_ALL},
        {WinBuiltinAdministratorsSid, GENERIC_ALL},
        {WinInteractiveSid, GENERIC_READ | GENERIC_WRITE},
    };

    BYTE sidStorage[3][SECURITY_MAX_SID_SIZE] = {};
    EXPLICIT_ACCESSW entries[3] = {};
    for (int i = 0; i < 3; ++i) {
        DWORD sidSize = SECURITY_MAX_SID_SIZE;
        if (!::CreateWellKnownSid(specs[i].sidType, nullptr, sidStorage[i], &sidSize))
            return false;
        entries[i].grfAccessPermissions = specs[i].access;
        entries[i].grfAccessMode = GRANT_ACCESS;
        entries[i].grfInheritance = NO_INHERITANCE;
        entries[i].Trustee.TrusteeForm = TRUSTEE_IS_SID;
        entries[i].Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
        entries[i].Trustee.ptstrName = reinterpret_cast<LPWCH>(sidStorage[i]);
    }

    if (::SetEntriesInAclW(3, entries, nullptr, &acl) != ERROR_SUCCESS) {
        acl = nullptr;
        return false;
    }]=])

        string(FIND "${_ws}" "${_sid_old}" _sid_pos)
        if(_sid_pos EQUAL -1)
            message(FATAL_ERROR
                "LocalSocketWindows.cpp 结构已变化（找不到 buildPipeSecurity 的 SID 锚点），"
                "无法注入管道 ACL 加固；请更新 PatchDaemonBranding.cmake。")
        endif()
        string(REPLACE "${_sid_old}" "${_sid_new}" _ws "${_ws}")
        set(_changed TRUE)
    endif()

    set(_doc_old [=[/// FILE_FLAG_FIRST_PIPE_INSTANCE 探测重名；每次 CreateNamedPipeW 均传入
/// 授予 Everyone（WinWorldSid）GENERIC_READ|GENERIC_WRITE 的 DACL——低权限
/// 前端可连接管理员 daemon，对齐 Qt QLocalServer 的 WorldAccess 语义）。]=])
    set(_doc_new [=[/// FILE_FLAG_FIRST_PIPE_INSTANCE 探测重名；每次 CreateNamedPipeW 均传入
/// 仅授予 LocalSystem / Administrators / INTERACTIVE 的 DACL（见
/// buildPipeSecurity），低权限交互用户可连接 daemon，非交互令牌被拒；管道另带
/// PIPE_REJECT_REMOTE_CLIENTS，远程客户端由内核直接拒绝。]=])

    set(_hdr_old [=[    /// 构建 Everyone（WinWorldSid）读写授权 DACL 与安全属性]=])
    set(_hdr_new [=[    /// 构建 LocalSystem / Administrators / INTERACTIVE 授权 DACL 与安全属性]=])

    set(_mem_old [=[    /// Everyone SID / DACL / 绝对格式安全描述符存储（listen 期构建）
    std::vector<BYTE> worldSid;
    PACL acl = nullptr;]=])
    set(_mem_new [=[    /// DACL / 绝对格式安全描述符存储（listen 期构建）
    PACL acl = nullptr;]=])

    set(_alive_old [=[    /// 存活哨兵：与 worldSid 等同生命周期，供等待回调探测接受器存活]=])
    set(_alive_new [=[    /// 存活哨兵：与接受器同生命周期，供等待回调探测接受器存活]=])

    set(_state_old [=[/// Windows 接受器实现状态：预创建管道实例队列 + Everyone DACL + 在途接受]=])
    set(_state_new [=[/// Windows 接受器实现状态：预创建管道实例队列 + 受限 DACL + 在途接受]=])
    foreach(_name IN ITEMS doc hdr mem alive state)
        set(_old "${_${_name}_old}")
        set(_new "${_${_name}_new}")
        string(FIND "${_ws}" "${_old}" _pos)
        if(NOT _pos EQUAL -1)
            string(REPLACE "${_old}" "${_new}" _ws "${_ws}")
            set(_changed TRUE)
        endif()
    endforeach()

    # 旧版 ACL 补丁文本升级：补上远端拒绝说明（幂等）。
    set(_doc_old2 [=[非交互令牌被拒。]=])
    set(_doc_new2 [=[非交互令牌被拒；管道另带 PIPE_REJECT_REMOTE_CLIENTS，远程客户端由内核直接拒绝。]=])
    string(FIND "${_ws}" "${_doc_old2}" _doc2_pos)
    if(NOT _doc2_pos EQUAL -1)
        string(REPLACE "${_doc_old2}" "${_doc_new2}" _ws "${_ws}")
        set(_changed TRUE)
    endif()

    # -----------------------------------------------------------------
    # PIPE_REJECT_REMOTE_CLIENTS 属于 dwPipeMode（CreateNamedPipeW 第 3 个参数），
    # 放进 dwOpenMode 会得到 ERROR_INVALID_PARAMETER(87)。写进 pipe mode 后由
    # 内核直接拒绝 SMB 远程客户端，与 DACL 形成双保险。
    # -----------------------------------------------------------------
    if(NOT _ws MATCHES "BINEASYTIER_PIPE_REMOTE_PATCH")
        set(_mode_old [=[        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, PIPE_UNLIMITED_INSTANCES,]=])
        set(_mode_new [=[        // BINEASYTIER_PIPE_REMOTE_PATCH：拒绝远程客户端，仅允许本机进程连接。
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
        PIPE_UNLIMITED_INSTANCES,]=])
        string(FIND "${_ws}" "${_mode_old}" _mode_pos)
        if(_mode_pos EQUAL -1)
            message(FATAL_ERROR
                "LocalSocketWindows.cpp 结构已变化（找不到 CreateNamedPipeW 的 dwPipeMode 锚点），"
                "无法注入 PIPE_REJECT_REMOTE_CLIENTS；请更新 PatchDaemonBranding.cmake。")
        endif()
        string(REPLACE "${_mode_old}" "${_mode_new}" _ws "${_ws}")
        set(_changed TRUE)
    endif()

    if(_changed)
        file(WRITE "${_win_socket}" "${_ws}")
    endif()

    set(_readme "${root}/README.md")
    if(EXISTS "${_readme}")
        file(READ "${_readme}" _rm_orig)
        string(REPLACE "\r\n" "\n" _rm "${_rm_orig}")
        set(_rm_old [=[- **无鉴权**：本地 socket 对所有本地用户开放（Windows 命名管道授予 Everyone 读写权限，等价于 Qt `QLocalServer::WorldAccessOption` 语义），允许非 root/非管理员前端连接高权限运行的 daemon。socket 上没有任何认证或加密，**任何本地用户都可发起请求**，请仅在本机可信环境运行。]=])
        set(_rm_new [=[- **仅交互用户可连接（Windows）**：命名管道 DACL 限定 LocalSystem、Administrators 与 INTERACTIVE（S-1-5-4，交互登录用户）；远程网络登录与服务类令牌不含 INTERACTIVE，同样无法连接；管道另带 PIPE_REJECT_REMOTE_CLIENTS，远程客户端由内核直接拒绝。socket 上仍没有认证或加密，同一交互用户的其他进程都可发起请求，请仅在本机可信环境运行。POSIX 平台 socket 权限仍为 0666（未做 SO_PEERCRED 校验），非可信多用户主机请勿启用 daemon。]=])
        string(FIND "${_rm}" "${_rm_old}" _rm_pos)
        if(NOT _rm_pos EQUAL -1)
            string(REPLACE "${_rm_old}" "${_rm_new}" _rm "${_rm}")
            file(WRITE "${_readme}" "${_rm}")
        endif()

        # 已打过补丁的 checkout：把旧说明升级为带 PIPE_REJECT_REMOTE_CLIENTS 的版本（幂等）。
        set(_rm_old2 [=[远程网络登录与服务类令牌不含 INTERACTIVE，同样无法连接。]=])
        set(_rm_new2 [=[远程网络登录与服务类令牌不含 INTERACTIVE，同样无法连接；管道另带 PIPE_REJECT_REMOTE_CLIENTS，远程客户端由内核直接拒绝。]=])
        string(FIND "${_rm}" "${_rm_old2}" _rm2_pos)
        if(NOT _rm2_pos EQUAL -1)
            string(REPLACE "${_rm_old2}" "${_rm_new2}" _rm "${_rm}")
            file(WRITE "${_readme}" "${_rm}")
        endif()
    endif()

    message(STATUS "bineasytier-daemon pipe ACL hardening applied")
endfunction()

_bineasytier_patch_pipe_acl("${_root}")
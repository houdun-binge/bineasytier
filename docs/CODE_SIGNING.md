# 代码签名指南（Azure Trusted Signing）

未签名安装包会被 Windows SmartScreen 拦截（「未知发布者」警告），装机量上来后这是最大下载转化摩擦。推荐 Azure Trusted Signing：月费约 9.9 美元，无需 EV 实体证书，CI 原生集成，微软背书的信誉体系。

## 一、开通 Trusted Signing（网页操作，约 15 分钟）

1. 前置：Azure 订阅（免费层即可）。
2. 打开 <https://portal.azure.com>，搜索 **Trusted Signing**，创建资源：
   - 资源名（Account Name）：如 `bineasytier`
   - 区域：任选（建议 `Central US`）
   - 定价：Premium（$9.99/月，含 5000 次签名；Basic 免费仅限公共预览且无公开分发资格）
3. 资源创建后进入 **Account settings → Certificate profiles → Create**：
   - 类型选 **Public Trust**（公有信任，SmartScreen 认这个）
   - Profile 名：如 `bineasytier-public`
   - Identity Validation（身份验证）：企业/个人实名，首次签名前必须通过审核（1-7 个工作日）。个人开发者准备身份证件 + 地址证明。
4. 记录 **Endpoint**：形如 `https://eus.codesigning.azure.net/`（东亚区为 `https://eus.codesigning.azure.net`，具体以资源概览页显示为准）。

## 二、创建 Azure AD 应用（给 CI 用服务主体）

1. Portal → Microsoft Entra ID → App registrations → **New registration**：
   - 名称 `bineasytier-codesign`，账户类型选单租户即可。
2. 注册后记录 **Application (client) ID** 与 **Directory (tenant) ID**。
3. Certificates & secrets → **New client secret**，复制 secret **Value**（只显示一次）。
4. 给应用授权访问 Trusted Signing 资源：
   Trusted Signing 资源 → Access control (IAM) → **Add role assignment** → 角色 `Code Signing Account Signer`（内置）→ 成员选上面的 `bineasytier-codesign`。

## 三、配置 GitHub Secrets（仓库 houdun-binge/bineasytier）

Settings → Secrets and variables → Actions → New repository secret，共 6 个：

| Secret 名 | 值 |
|---|---|
| `AZURE_TRUSTED_SIGNING_TENANT_ID` | Directory (tenant) ID |
| `AZURE_TRUSTED_SIGNING_CLIENT_ID` | Application (client) ID |
| `AZURE_TRUSTED_SIGNING_CLIENT_SECRET` | 第 2.3 步 secret Value |
| `AZURE_TRUSTED_SIGNING_ENDPOINT` | 如 `https://eus.codesigning.azure.net/` |
| `AZURE_TRUSTED_SIGNING_ACCOUNT_NAME` | 第 1.2 步资源名，如 `bineasytier` |
| `AZURE_TRUSTED_SIGNING_CERTIFICATE_PROFILE` | 第 1.3 步 profile 名，如 `bineasytier-public` |

## 四、启用

`.github/workflows/build-release.yml` 的 windows-zip job 已内置签名步骤（`Sign binaries`），Secrets 配齐即自动生效，未配置时自动跳过，无需改 workflow。

签名范围：`build/Output` 下全部 exe/dll（签名后 Inno Setup 与 SFX 打包，安装包外壳由 Inno 的 `SignTool` 再次签名——见下）。

> 注意：当前签名步骤在 **Inno Setup 打包前**，只签了内部二进制。若要签安装包外壳，需在 Inno Setup 配置里加 SignTool（`package.iss` 的 `[Setup]` 段加 `SignTool=signtool`），并把签名步骤中 `files-folder-filter` 的产物路径扩展到 `build/Package`。首次打通 CI 签名后再补。

## 五、验证

1. 本机下载 CI 产物 → 右键 → 属性 → 数字签名，应显示 Trusted Signing 证书。
2. `Get-AuthenticodeSignature .\bineasytier_v1.2.6_windows_amd64_setup.exe` → Status 应为 `Valid`。
3. 首次发布后的 SmartScreen 信誉需要几百次安装积累，短期内仍可能弹「更多信息」，属正常现象。

## 替代方案对比

| 方案 | 年成本 | SmartScreen 信誉 | 适合 |
|---|---|---|---|
| Azure Trusted Signing | ~$120 | 微软云信誉，见效快 | **推荐** |
| EV Code Signing（DigiCert 等） | $300-700 | 立即全量信誉 | 有企业资质 |
| 自签 / 无签名 | 0 | 无，SmartScreen 拦截 | 仅内网分发 |

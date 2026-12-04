/**
 * @file ConfigUrlCodec.h
 * @brief `bin://` 分享链接与 TOML 文本的互转。
 *
 * 链接格式：`bin://` + Base64Url( JSON )，JSON 形如
 * `{"v":1,"d":{"<fieldId>": <value>, ...}}`。
 *
 * 字段以**数字 ID** 而非名字出现，ID 来自 `field_mapping.json`。
 * 好处是链接短；代价是映射表一旦变动，旧链接就会解错字段 ——
 * 因此该表只能追加，不能修改既有 ID。
 */
#pragma once

#include <QString>

/** @brief 编解码结果：成功时 value 有效，失败时 error 可直接展示给用户。 */
struct ConfigTextResult {
    bool success = false;
    QString value;
    QString error;

    static ConfigTextResult ok(const QString &value) { return {true, value, {}}; }
    static ConfigTextResult fail(const QString &error) { return {false, {}, error}; }
};

class ConfigUrlCodec {
public:
    /**
     * @brief 指定映射表路径并丢弃已加载的缓存。
     *
     * 生产环境用资源内嵌的 `:/field_mapping.json`；测试用它指向临时文件，
     * 以便覆盖"映射表缺失"等异常路径。
     */
    static void setMappingFilePath(const QString &path);

    /** @brief TOML → `bin://` 链接；语法错误时返回失败原因。 */
    static ConfigTextResult encodeToml(const QString &toml);

    /**
     * @brief `bin://` 链接 → TOML。
     *
     * 对粘贴场景做容错：首尾引号、内部换行与空格都会被剥离。
     * 识别到官方 `easytier://` 链接时给出明确提示，而不是笼统的"格式错误"。
     */
    static ConfigTextResult decodeUrl(const QString &url);
};

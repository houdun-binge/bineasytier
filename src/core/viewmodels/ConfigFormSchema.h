/**
 * @file ConfigFormSchema.h
 * @brief 配置编辑器的表单结构元数据（分组卡片 + 字段描述）。
 *
 * 这里是「页面长什么样」的唯一事实来源：分组、顺序、显示名、控件类型全在此声明，
 * QML 渲染器只管按 type 分发。把它从 ViewModel 里拆出来的原因有两条：
 * - 它是纯数据构造，不含任何编辑状态，改版式不应触碰状态机
 * - 语言切换时只需整块重建，不必连着 ViewModel 一起想
 */
#pragma once

#include <QVariantList>

namespace bineasytier::config_form {

/**
 * @brief 构建两页签（基础 / 高级）的表单结构元数据。
 *
 * 每个元素为一张卡片：
 *   { tab: "basic"|"advanced", cardKey, cardTitle, fields: [字段描述...] }
 * 字段描述：
 *   { key, title, type, placeholder?, options?, from?, to?, addTitle?, addDefault?, dedupe? }
 * - key 与 ConfigEditorViewModel 的具名 Q_PROPERTY 同名，值经 fieldValue/setFieldValue 读写
 * - type 为渲染器类型：switch / textField / password / comboBox / spinBox /
 *   stringList / serverList / proxyNetworkList / filePath / keyActions
 * - 字段间联动禁用（dhcp→ipv4、白名单开关→输入框）属于 UI 逻辑，由 QML 侧实现
 *
 * 翻译上下文沿用 "ConfigEditorViewModel"，既有 .ts 条目无需迁移。
 */
QVariantList buildSections();

}  // namespace bineasytier::config_form

import re

zh_tw = {
    "关闭": "關閉", "网络配置": "網路設定", "节点收藏": "節點收藏", "日志": "日誌",
    "设置": "設定", "BinEasyTier": "BinEasyTier", "展开": "展開", "收起": "收起",
    "主题：自动": "主題：自動", "主题：亮色": "主題：亮色", "主题：暗色": "主題：暗色",
    "语言": "語言", "BinEasyTier v%1": "BinEasyTier v%1",
}
en = {
    "关闭": "Close", "网络配置": "Networks", "节点收藏": "Favorites", "日志": "Logs",
    "设置": "Settings", "BinEasyTier": "BinEasyTier", "展开": "Expand", "收起": "Collapse",
    "主题：自动": "Theme: Auto", "主题：亮色": "Theme: Light", "主题：暗色": "Theme: Dark",
    "语言": "Language", "BinEasyTier v%1": "BinEasyTier v%1",
}

def fill(path, table):
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()
    def repl(m):
        block = m.group(0)
        if "unfinished" not in block:
            return block
        sm = re.search(r"<source>([^<]+)</source>", block)
        if not sm:
            return block
        text = sm.group(1)
        tm = re.search(r'<translation type="unfinished">([^<]*)</translation>', block)
        if tm:
            existing = tm.group(1)
            if existing.strip():
                # heuristic 预填已有译文：去掉 unfinished 标记即可
                return block.replace('<translation type="unfinished">' + existing + '</translation>',
                                     '<translation>' + existing + '</translation>')
            if text in table:
                return block.replace('<translation type="unfinished"></translation>',
                                     '<translation>' + table[text] + '</translation>')
        return block
    out = re.sub(r"<message>.*?</message>", repl, src, flags=re.S)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(out)
    print(path, "remaining unfinished:", out.count("unfinished"))

fill("BinEasyTier_zh_TW.ts", zh_tw)
fill("BinEasyTier_en.ts", en)

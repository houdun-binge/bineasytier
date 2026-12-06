import re

zh_tw = {
    "关闭": "關閉", "网络配置": "網路設定", "节点收藏": "節點收藏", "日志": "日誌",
    "设置": "設定", "BinEasyTier": "BinEasyTier", "展开": "展開", "收起": "收起",
    "主题：自动": "主題：自動", "主题：亮色": "主題：亮色", "主题：暗色": "主題：暗色",
    "材质：简洁": "材質：簡潔", "材质：柔光玻璃": "材質：柔光玻璃", "材质：清透磨砂": "材質：清透磨砂",
    "语言": "語言", "BinEasyTier v%1": "BinEasyTier v%1",
    # 一期 B：新建向导 + 卡片速率
    "↓ %1  ↑ %2": "↓ %1  ↑ %2",
    "新建网络": "新建網路", "模式": "模式", "参数": "參數", "节点": "節點", "确认": "確認",
    "快速加入": "快速加入",
    "加入已有的 EasyTier 网络，只需网络名与密钥": "加入已有的 EasyTier 網路，只需網路名稱與金鑰",
    "自建网络": "自建網路",
    "创建自己的虚拟网络，可自定义网段与节点": "建立自己的虛擬網路，可自訂網段與節點",
    "从 TOML 文件或 URL 导入完整配置，无需向导": "從 TOML 檔案或 URL 匯入完整設定，無需精靈",
    "配置名称": "設定名稱",
    "在本应用中显示的名字，如&quot;我的局域网&quot;": "在本應用中顯示的名稱，如&quot;我的區域網路&quot;",
    "网络名称": "網路名稱", "EasyTier 网络标识，加入方须一致": "EasyTier 網路識別，加入方須一致",
    "网络密钥": "網路金鑰", "同网络名 + 密钥的设备才能加入": "同網路名稱 + 金鑰的裝置才能加入",
    "主机名": "主機名稱", "选填，留空自动生成": "選填，留空自動生成",
    "自动分配 IP (DHCP)": "自動分配 IP (DHCP)", "自动分配 IP": "自動分配 IP",
    "本机虚拟 IP": "本機虛擬 IP", "如 10.144.144.1/24": "如 10.144.144.1/24",
    "对等节点": "對等節點",
    "可跳过：之后在配置页随时添加。每行一条 peer URI，可空格分隔公钥，# 开头为注释。":
        "可跳過：之後在設定頁隨時新增。每行一條 peer URI，可空格分隔公鑰，# 開頭為註解。",
    "tcp://public.easytier.top:11010": "tcp://public.easytier.top:11010",
    "IP 分配": "IP 分配", "DHCP 自动": "DHCP 自動", "无": "無", "%1 条": "%1 條",
    "创建后立即启动": "建立後立即啟動", "上一步": "上一步", "创建网络": "建立網路", "下一步": "下一步", "退出程序": "結束程式",
    "应用": "應用", "放弃": "放棄",
}
en = {
    "关闭": "Close", "网络配置": "Networks", "节点收藏": "Favorites", "日志": "Logs",
    "设置": "Settings", "BinEasyTier": "BinEasyTier", "展开": "Expand", "收起": "收起".replace("收起", "Collapse"),
    "主题：自动": "Theme: Auto", "主题：亮色": "Theme: Light", "主题：暗色": "Theme: Dark",
    "材质：简洁": "Material: Simple", "材质：柔光玻璃": "Material: Soft Glass", "材质：清透磨砂": "Material: Frosted",
    "语言": "Language", "BinEasyTier v%1": "BinEasyTier v%1",
    # Phase B: new-network wizard + card live rates
    "↓ %1  ↑ %2": "↓ %1  ↑ %2",
    "新建网络": "New Network", "模式": "Mode", "参数": "Parameters", "节点": "Peers", "确认": "Review",
    "快速加入": "Quick Join",
    "加入已有的 EasyTier 网络，只需网络名与密钥": "Join an existing EasyTier network with just a name and secret",
    "自建网络": "Create Network",
    "创建自己的虚拟网络，可自定义网段与节点": "Create your own virtual network with custom subnets and peers",
    "从 TOML 文件或 URL 导入完整配置，无需向导": "Import a full TOML config from file or URL — no wizard needed",
    "配置名称": "Profile Name",
    "在本应用中显示的名字，如&quot;我的局域网&quot;": "Name shown in this app, e.g. &quot;My LAN&quot;",
    "网络名称": "Network Name", "EasyTier 网络标识，加入方须一致": "EasyTier network identifier, must match on joiners",
    "网络密钥": "Network Secret", "同网络名 + 密钥的设备才能加入": "Only devices with the same name + secret can join",
    "主机名": "Hostname", "选填，留空自动生成": "Optional, auto-generated if left empty",
    "自动分配 IP (DHCP)": "Assign IP automatically (DHCP)", "自动分配 IP": "Assign IP automatically",
    "本机虚拟 IP": "Local Virtual IP", "如 10.144.144.1/24": "e.g. 10.144.144.1/24",
    "对等节点": "Peer Nodes",
    "可跳过：之后在配置页随时添加。每行一条 peer URI，可空格分隔公钥，# 开头为注释。":
        "Optional: add later in the config page. One peer URI per line, optionally followed by a public key; lines starting with # are comments.",
    "tcp://public.easytier.top:11010": "tcp://public.easytier.top:11010",
    "IP 分配": "IP Assignment", "DHCP 自动": "DHCP (auto)", "无": "None", "%1 条": "%1 item(s)",
    "创建后立即启动": "Start right after creation", "上一步": "Back", "创建网络": "Create Network", "下一步": "Next", "退出程序": "Quit",
    "应用": "Apply", "放弃": "Discard",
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

# 串口板（serial-board）

简体中文 · [English](README.en.md)

主窗口左栏多一页“串口板”：在页面上选串口和波特率，打开后按行显示板子发来的文字，也能发一行回去、开关 DTR 与 RTS（`hardware.request` / `open` / `onData` / `write` / `setSignals`）。

## 文件

| 文件 | 内容 |
|:--|:--|
| `manifest.json` | 一个应用脚本、一个主窗口页面；权限 `hardware` |
| `src/main.ts` | 选串口、打开与关闭、收发、DTR / RTS，以及画页面 |
| `tsconfig.json` | 给 `gs check` 和编辑器用 |

## 试一试

1. `gs validate examples\extensions\serial-board`，`gs check examples\extensions\serial-board`。
2. `gs pack examples\extensions\serial-board -o serial-board.gsext`，在扩展页“从文件安装…”，打开它并同意 `hardware` 权限。
3. 把一块 Arduino（或 CH340、CP2102 这类 USB 转串口板）插上电脑，在设备管理器里能看到它占了一个 COM 口。
4. 左栏多了“串口板”一页。点“Choose serial ports…”，在弹窗里勾选这块板子：扩展只能打开用户勾过的设备，勾选按整个扩展记住。
5. 在“Baud rate”里选板子程序用的速度（下面是 115200；程序里写 9600 就选 9600），点“Open”。页面上“Open … at … baud”说明已经打开。
6. 板子发来的内容按行出现在“Received”里，只留最近 100 行。在“Send”里输入文字点“Send”（“End the line”开着时末尾补 `\r\n`，也就是回车换行），板子就收到这一行。“Clear”清空已经收到的内容。
7. “DTR”与“RTS”开关随时改这两条控制线；没打开时改的值在下次打开时生效。
8. 拔掉板子、板子出错或被收回权限时，页面顶上写“Disconnected: …”；点“Close”则回到“Not open”。

板子上可以烧一个回显程序，收到一行就原样发回去：

```cpp
void setup() {
  Serial.begin(115200);
  Serial.println("serial-board ready");
}

void loop() {
  if (Serial.available() > 0) {
    String line = Serial.readStringUntil('\n');
    Serial.print("echo: ");
    Serial.println(line);
  }
}
```

换了波特率就把 `Serial.begin` 和页面上的“Baud rate”改成一样。没有板子时，一个 USB 转串口板把 TX 与 RX 短接也能看到自己发出去的一行被收回来（`End the line` 开着才发得出一整行）。

## 怎么做的

- “Choose serial ports…” 调 `hardware.request({ kind: "serial" })`，GameScrcpy 列出连着的串口让用户勾选；`hardware.list()` 给出已经允许的那些，页面上的“Port”选项就是它，没连着的写成“… (not connected)”。设备没勾过就打不开（`GS-API-081`）。
- “Open”用 `hardware.open(id, { baudRate, dtr, rts, scope: "logic" })` 打开。事件处理函数本身是一个任务，不写 `scope` 的设备随这次任务结束关掉，串口就会在点完之后立刻断开；写 `"logic"` 之后它一直开着，直到 `close()`、拔掉、或者这个逻辑停止或重载。串口是独占的：同一个口在 GameScrcpy 里只能开一次，被别的程序占着时打开失败（`GS-API-083`），原因写在页面顶上。
- 收到数据时 `onData` 把字节按 UTF-8 解码、按行切开：`\n`、`\r\n` 和单独的 `\r` 都算换行，一行太长就截断。一块数据末尾不完整的 UTF-8 字节留到下一块再拼，所以一个汉字被拆在两块里也不会变成乱码。
- “Send”用 `write` 发这一行文字（“End the line”开着时末尾补 `\r\n`）；“DTR”“RTS”用 `setSignals({ dtr, rts })`。
- 设备自己断开时 `onClose` 给出 `reason`（拔掉、出错、权限被收回），页面写成“Disconnected: …”。
- “Open”的点击处理函数开完设备就正常返回，不再等一个永远不完成的 Promise；“Close”调 `device.close()`。逻辑停止或脚本重载时，GameScrcpy 先跑完任务级的清理、再释放逻辑级的资源，所以这个串口也会在那时关掉，不会留在宿主里。
- 波特率和上次选的串口存在 `store` 里，下次启动还在；DTR 与 RTS 每次从打开状态开始。

## 常见问题

- **打开时写“GS-API-083”**：串口被别的程序占着。串口监视器、厂商的烧录工具或另一个扩展打开着同一个口时都会这样，页面顶上写着 Windows 给的原因。关掉那个程序再点“Open”。
- **收到的是乱码**：两边的波特率不一样。把“Baud rate”改成板子 `Serial.begin` 里的那个（常见 9600 与 115200），关掉再打开。
- **列表里没有这块板子**：板子没插好、驱动没装（老芯片要装厂商驱动），或者“Choose serial ports…”打开时它还没连上。设备管理器里能看到“USB-SERIAL CH340 (COMx)”这样的名字后再试一次。
- **打开后马上“Disconnected”**：板子被拔掉、复位或供电不足；插好后重新“Open”。
- **发出去没有回应**：TX、RX 接反了（板子的 TX 接转接板的 RX，反之亦然），或者板子程序没有在读串口。

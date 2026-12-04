# 奶娃跑酷 · Naowa Run

一个用**纯 C（单文件、零第三方库）**写的三车道跑酷游戏：在普通终端里用「半块字符」输出 **120×72** 画面——主角是奶龙演化而来的黄色奶娃：大头、绿瞳凸眼、小角、笑脸流口水，抱着珍珠奶茶在奶茶镇狂奔。

画面**不再是像素风**：内部按 3×3 超采样渲染带光照的立体形状（漫反射 + 高光 + 边缘光 + 接触阴影 + 墨线描边），再降采样成终端像素，所以边缘是平滑过渡的，颜色也是 24 位真彩。

![cover](screenshots/shot_1_cover.png)

## 一、编译与运行

### 1. 前置条件

- **一个 C 编译器**：MSVC / gcc / clang / TinyCC 任选其一，**零第三方库**
- **终端**：宽度 ≥ 122 列、高度 ≥ 39 行（Windows 建议用 **Windows Terminal**，真彩支持最好；程序启动时会尝试调整窗口并提示）
- 仓库**不含编译产物**（`*.exe` 已在 `.gitignore` 里排除），需要先自己编译

### 2. 编译

以下命令都在**仓库根目录**执行，源文件名为 `naowa_run.c`。

**Windows · 一键脚本（推荐）**

```bat
build.bat
```

> 脚本会自动定位 MSVC（手设 `INCLUDE`/`LIB`，不依赖 vcvars），失败再依次回退 gcc、TinyCC。

**Windows · 手敲命令**

```bat
:: MSVC —— 在 "x64 Native Tools Command Prompt for VS" 里执行
cl /nologo /O2 /utf-8 /W3 /Fe:naowa.exe naowa_run.c

:: MinGW / gcc
gcc -O2 -o naowa.exe naowa_run.c

:: TinyCC（请用 32 位版本，原因见本节末尾的编译器注意）
tcc -O2 -o naowa.exe naowa_run.c
```

**Linux / macOS**

```bash
gcc -O2 -o naowa naowa_run.c -lm
# 或者
clang -O2 -o naowa naowa_run.c -lm
```

> `-lm` 不能省：`math.h` 的 `fminf` / `sinf` / `powf` 需要显式链接数学库（Windows 下 MSVC / MinGW 默认已链，所以那边不用加）。
> 源码用 `#ifdef _WIN32` 做了双实现（Win32 控制台 API / POSIX `termios`），Linux 和 macOS 直接编译即可。

编译成功后，当前目录会得到 `naowa.exe`（Windows）或 `naowa`（Linux / macOS）。

### 3. 运行

```bat
naowa.exe
```

```bash
./naowa
```

### 4. 命令行参数

| 命令 | 作用 |
| --- | --- |
| `naowa.exe` | 开始游戏 |
| `naowa.exe --demo` | 看 AI 机器人自动演示 |
| `naowa.exe --shots out` | 导出 4 张 `out_*.bmp` 截图（从超采样缓冲导出，默认 720×432） |
| `naowa.exe --obstacles out` | 导出 `out_obstacles.bmp`：三个障碍居中、默认 6 倍放大，用来看材质和描边 |
| `naowa.exe --bench 200` | 只算渲染耗时跑 200 帧，打印 ms/帧 与 fps（纯 CPU，不含终端输出） |
| `naowa.exe --256` | 强制 256 色模式（老终端配色发灰时用） |
| `naowa.exe --tc` | 强制真彩模式（覆盖自动探测） |
| `naowa.exe --check` | 渲染自检：统计画面亮度分布与颜色数，确认没画崩 |
| `naowa.exe --selftest` | 无交互自检：机器人跑 2700 帧，输出死亡次数 / 得分 |
| `naowa.exe --dump` | 把一帧按字符格打印成文本，排查排版用 |

> `--shots` / `--obstacles` 的第二个参数是放大倍数（默认 6），例如 `naowa.exe --shots out 8`。

> **编译器注意**：TinyCC 的 **64 位** Windows 版本有寄存器分配 bug——把「多个现算的浮点表达式」直接当实参传给函数时，前两个参数会被后一个覆盖，画面会出现错位色块。本工程用 **MSVC / gcc / 32 位 tcc** 都正常；如果只能用 tcc，请用 `tcc-0.9.27-win32`（32 位版本按栈传参，没有这个问题）。
>
> 作者本机测速用的 `naowa.exe` 就是 **32 位 TinyCC 0.9.27** 编的（`--bench 200` 约 20 ms/帧，离 30 fps 的 33 ms 预算还有余量）。仓库不收录这个 exe，请自行编译。

## 二、操作

| 按键 | 作用 |
| --- | --- |
| `←` `→` / `A` `D` | 左右换道 |
| `↑` / `W` / `空格` | 跳（越过牛奶盒） |
| `↓` / `S` | 滑铲（钻过奶盖横杆） |
| `P` | 暂停 / 继续 |
| `R` | 重开（失败画面） |
| `Q` / `ESC` | 退出 |

## 三、玩法

三条跑道，三种障碍各有唯一解法。**障碍物统一是深色材质**（藏青奶盒、深可可横杆、焦糖奶茶桶），和明亮的天空、路面拉开对比，一眼就能认出危险物——但深不等于糊：每种材质都有一整条**四段色阶**（暗部 / 固有色 / 受光 / 轮廓光），所以远看是黑影，近看是打得开光的实物。

| 障碍 | 形象 | 解法 |
| --- | --- | --- |
| 牛奶盒 | 藏青盒身 + 银色折角屋顶 + 琥珀色奶标 + 奶滴图标；三面分别受光，有折痕和印刷色带 | **跳**过去 |
| 巨型奶茶桶 | 焦糖奶茶body、奶油顶盖、粉吸管、杯底珍珠；柱面有主光 + 反弹光 + 两道高光条 | 只能**换道** |
| 奶盖横杆 | 深可可横梁 + 奶油盖顶 + 三道挂下来的奶滴 + 巧克力立柱 | **滑铲**钻过去 |

![obstacles](screenshots/shot_5_obstacles.png)

> 上面这张是 `naowa.exe --obstacles` 出的素材图（6 倍放大，直接从超采样缓冲导出）：盒子的三条面各自受光、奶茶桶的柱面有主光和反弹光、横杆的奶油盖压在可可横梁上，深色不再是"一坨黑"。

道具与奖励（保持明亮暖色，和深色障碍形成语义区分）：

| 道具 | 效果 |
| --- | --- |
| 金币 | +10 分，带自转与金属高光 |
| 奶瓶护盾 | 抵一次撞击，破了不掉命 |
| 加速奶盖（青色闪电球） | 5 秒加速 + 得分倍率提升，身后出现氮气拖尾 |
| 飞行奶翼（紫色羽翼） | 6 秒飞行，浮空越过**所有**障碍 |

- 3 条命，撞到会短暂无敌闪烁 + 屏幕抖动。
- 越跑越快（9 → 22 单位/秒，加速时再 +9），障碍间隔按速度动态收紧。
- 最高分写在同目录 `naowa_best.txt`。

## 四、画面是怎么画出来的

整套渲染没有图形库，只有 ANSI 转义序列 + 自己写的软光栅：

1. **超采样缓冲**：内部画布 `unsigned char fbr[216][360][3]`，即逻辑像素的 3×3；所有形状先按 3 倍分辨率光栅化。
2. **降采样**：`downsample()` 做 3×3 盒式滤波 → `pxr[72][120][3]`，斜边和曲线因此有抗锯齿（这是"不像素风"的关键）。
3. **光照模型**：一束左上前方的暖色主光，`diffuse = max(0, n·L)`，指数高光（`ballS` / `cylS` 内部算），再叠一层 Fresnel 边缘光让深色物体在浅背景上仍有轮廓。
4. **立体形状原语**：`ballS` 球/椭球、`cylS` 圆柱（横向光照渐变）、`polyG` 任意凸多边形（带竖向渐变，用来搭盒子的三个面）、`blobA` 羽化软圆、`shadowS` 接触阴影（乘法混合）、`glowS` 加色辉光、`ringS` 环。
5. **三个"提画质"的原语**（障碍物主要靠它们，也是颜色层次从 2 级涨到 6–8 级的原因）：
   - `panelS` **受光平面**：一条面同时叠竖向渐变（上亮下暗）+ 水平衰减（光在左上）+ 高光带（腰线）+ 受光边轮廓光 + 底部接触 AO，一次扫出六七档明度。
   - `cylR` **带双高光的圆柱**：主光瓣 + 右侧冷反弹 + 两道高光条 + 边缘 Fresnel + 底部压暗，奶茶桶和立柱用它。
   - `edgeS` **抗锯齿折线**：既画墨线轮廓（深色物体靠一圈墨线从路面上"脱"出来，远处 8 像素宽也不糊），也画亮边高光，一笔两用。
6. **透视**：`scale(d) = 1/(1 + 0.45d)`，屏幕行 = 地平线 + 高度 × scale；车道 x 由该行路面半宽推出。路缘石和车道虚线用**世界坐标四边形**铺，因此是真实透视而不是逐行填色，斜边不会出锯齿。
7. **景深**：`fogBand()` 在消失点上方做一层大气雾，远处物体自然融进天色。
8. **输出**：一个字符格 = 上下两个逻辑像素，用 `▀` 画；真彩走 `ESC[38;2;r;g;bm`（颜色变化小于 2 级就不重发，省带宽），`--256` 时对 240 个 xterm 色做**感知空间**（平方根压缩后加权）的最近色匹配，深色材质不会全被并到一个近黑格。
9. **导出**：`writeShot()` 直接从超采样缓冲双线性放大，所以 PNG 不是"马赛克放大"。

## 五、代码地图（`naowa_run.c`，约 2600 行）

```
调色板      PAL[] / xtab[] / rgb2xterm()          颜色表 + 终端最近色
颜色         RGB / c3 cmix cmul clight cdark      浮点色运算
缓冲         fbr[216][360][3] → pxr[72][120][3]   超采样 + 降采样
原语         ellA blobA polyG ballS cylS
             panelS cylR edgeS
             shadowS glowS ringS spanSS          带光照/羽化的软光栅
背景         drawSky (渐变天空/云/山) fogBand
路面         drawRoad (路面 + 红白路缘 + 车道虚线 + 横条 + 草丛)
障碍/道具    drawCarton drawBobaCup drawGate drawCoin drawBottle
             drawBoost drawWingPair             全部体积光照明
角色         drawBaby (球体拼装，含翅膀/腮红/口水/手持奶茶)
终端层       consoleOn consoleOff readKey present (Win32 / POSIX 双实现)
游戏数据     Game / Player(含 boost/fly 计时) / Obj / Part
逻辑         gameUpdate updatePlayer updateCollision spawnWave doJump doSlide
界面         drawHUD drawTitle drawOver (文字层覆盖在像素层之上)
工具         botThink() 自动演示机器人 · writeShot() 截图导出
             makeObstacleSheet() 障碍物大图 · benchScene() 帧耗时
```

## 六、想改数值就改这几行

| 位置 | 含义 |
| --- | --- |
| `#define PX_W 120` / `#define PX_H 72` | 逻辑画布分辨率（改大更清晰，终端也要更大） |
| `#define SS 3` | 超采样倍数（3 = 9 次采样/像素；调到 4 更平滑但更吃 CPU） |
| `#define ROAD_HW 39.0f` | 路面底部半宽 |
| `#define HORIZON_Y 18.0f` | 地平线高度 |
| `g->speed = 9.0f + fminf(13.0f, g->dist * 0.035f)` | 速度曲线；加速加 `+9.0f` |
| `p->boost = 5.0f;` / `p->fly = 6.0f;` | 道具持续时间 |
| `p->vy = 94.0f;` / `340.0f` | 跳跃初速 / 重力 |
| `g->nextObstacle = ... 5.5f + g->speed * 0.45f` | 障碍密度 |
| `g->p.lives = 3` | 生命数 |
| `PAL[]` 里的 `C_NAVY0..C_NAVY3` | 奶盒的四段藏青（暗部/固有色/受光/轮廓光） |
| `PAL[]` 里的 `C_CARM0..C_CARM2` / `C_CHOC` / `C_PLUM` | 奶茶桶、横杆、横杆立柱的材质 |
| `panelS(..., kd, specT, specA, ...)` | 平面亮度（kd）、高光带高度（specT）与强度（specA） |
| `drawGate()` 里的 `cap` | 横杆顶上的奶油盖颜色，和横梁对比度的开关 |

角色造型集中在 `drawBaby()`：头/身是 `ballS`，眼睛是白球 + 绿瞳 + 黑瞳 + 高光，嘴是五边形"笑脸"加舌头，口水是带高光的蓝色水滴，改动半径就能调比例。

## 七、已知限制

- 终端里中文字符占两格，会让逐格排版的 HUD 错位，所以界面文字用英文（代码注释是中文）。
- 没有音效（终端发声要走 `Beep`，会卡主循环）。
- 真彩模式每帧要输出约 160 KB 转义序列，极老的终端（conhost）可能掉帧，可退 `--256`。
- 截图不含 HUD 文字（文字走字符层，不写进图像缓冲）。

---

做这个的初衷：把那只从奶龙演化而来的黄色奶娃塞进一个 C 程序里，证明不用图形库也能在终端跑出有体积光的画面。

## 八、许可

[MIT License](LICENSE) —— 随便用、随便改、随便发、随便商用，保留版权声明即可。欢迎 fork 和二次创作。

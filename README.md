# Quartz

Quartz 是对照本机 Java 版 Minecraft 1.8.9 与 Vineflower 反编译结果开发的 C++20 客户端。原版 JAR 用作本地资源来源，游戏由 `quartz` 运行。

Quartz 是独立项目，与 Mojang 或 Microsoft 无关联。本仓库的 Quartz 代码使用 [MIT 许可](LICENSE)。发布包不包含 Minecraft JAR、反编译源码或原版素材；请用官方启动器安装 Java 版 1.8.9，并在 Quartz 启动器中选择自己的 `1.8.9.jar`。需要声音时，请保留原版安装中的 `assets` 目录。

[下载预发行版本](https://github.com/c9X61Q/Quartz/releases) · [提交问题](https://github.com/c9X61Q/Quartz/issues) · [参与贡献](#参与贡献)

## 实机演示

<a href="https://github.com/c9X61Q/Quartz/blob/showcase/quartz-showcase.mp4"><img src="https://raw.githubusercontent.com/c9X61Q/Quartz/showcase/quartz-poster.jpg" alt="Quartz 实机宣传片封面，Mellow 光影下的树林" width="720"></a>

[观看宣传片（30 秒，1080p）](https://github.com/c9X61Q/Quartz/blob/showcase/quartz-showcase.mp4) · [下载 MP4](https://raw.githubusercontent.com/c9X61Q/Quartz/showcase/quartz-showcase.mp4) · [查看跑分记录](docs/performance-2026-12-23.md)

同一台机器、同一个本地 Java 1.8.9 服务器和同一机位，硬件 OpenGL、720p、视距 8，两边开启细致云层并关闭光影。两次独立采样取平均：**Quartz 约 1658 FPS，原版 Java 1.8.9 约 966 FPS**，Quartz 在这个场景约为原版的 **1.72 倍**。

帧率上限可在「选项 → 视频设置 → 最大帧率」从 10 FPS 调到「无限制」。跑分时关闭「垂直同步」，修改后需重启游戏。片中还演示了 Vulkan 的挖掘粒子与 OpenGL 的 Mellow 光影切换。

## 参与贡献

欢迎提交 bug 修复、原版行为对照、性能优化、文档和回归用例。对照以 **Java 版 1.8.9** 为准；如果准备改动协议、存档格式、生成规则或渲染架构，建议先开 Issue 说明现象、预期和影响范围。

1. Fork 仓库，从最新的 `main` 创建分支，围绕一个问题提交改动。
2. 先完成[源码构建](#运行与构建)。提交前运行 `ctest --test-dir build --output-on-failure`；涉及启动器时，再跑 `cargo test --locked --manifest-path launcher/Cargo.toml`。涉及渲染时，尽可能在 OpenGL 和 Vulkan 分别复现和验收，并注明未覆盖的后端。
3. 向 `c9X61Q/Quartz:main` 提交 PR。写明触发条件、原版与 Quartz 的行为差异、改动和验证结果。世界生成问题附种子、世界类型、维度与坐标；图形问题附系统、显卡、后端和截图；性能 PR 附测试场景、设置、硬件、采样方法及改动前后的数据。

报告问题时，请附 Quartz 版本或提交、复现步骤、预期与实际结果，以及去掉敏感信息的相关日志。PR 请勿包含原版 JAR、反编译源码、原版素材、个人存档或账号凭据。对照用例可以读取贡献者本机安装的原版资源。

## 运行与构建

图形启动器由 Rust + Tauri 编写，游戏由 C++20 / Qt 运行。解压发布包后，在 Linux 运行 `bin/quartz-launcher`，在 Windows 运行 `bin/quartz-launcher.exe`。保留解压后的目录结构。在「设置」选择本机的 `1.8.9.jar` 资源文件和渲染后端，然后回到「游戏」点击「启动 Quartz」。启动器只运行 Quartz 游戏，不下载或启动 Java 版实例。

Linux x86-64 预发行包针对 Debian 13（Qt 6.8.2），使用系统 Qt、WebKitGTK 4.1 和显卡驱动。渲染器使用 Qt 私有接口，其他发行版建议重新编译。Windows x86-64 需要 WebView2 Runtime；使用 Vulkan 需要相应的显卡驱动。第三方光影还依赖系统的 C 预处理器，可先用默认渲染验收运行环境。

在 Debian 13 上安装构建依赖：

```bash
sudo apt install build-essential cmake ninja-build zlib1g-dev \
  qt6-base-dev qt6-base-private-dev qt6-multimedia-dev qt6-shader-baker \
  libwayland-dev wayland-protocols libvulkan-dev \
  pkg-config libwebkit2gtk-4.1-dev libgtk-3-dev libssl-dev librsvg2-dev
```

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
cargo build --release --locked --manifest-path launcher/Cargo.toml
cmake --install build --prefix "$PWD/dist"
cp launcher/target/release/quartz-launcher dist/bin/
dist/bin/quartz-launcher
ctest --test-dir build --output-on-failure
```

源码构建还需安装 Rust stable。Windows 从源码构建和部署 Qt 的命令见 [CI 工作流](.github/workflows/ci.yml)。

构建不需要 Minecraft JAR。要启用读取原版贴图的护甲测试，在配置时设置 `-DQUARTZ_TEST_JAR=/path/to/1.8.9.jar`。

也可以直接运行 `build/quartz --opengl` 或 `build/quartz --vulkan`。创建世界时可以选择默认、超平坦、大型群系或放大化。新建的非超平坦世界使用生成版本 10：生成跨区块沼泽小屋和沙漠神殿，并在已接入装饰顺序的群系生成初始动物群。区块填充最后按逐列温度与方块光生成薄雪和冰。创建世界时可以关闭生成建筑。旧存档继续使用创建时的地形规则；版本 9 仍是丛林神庙的验证版本。

小屋、沙漠神殿和初始动物群用本机 1.8.9 JAR 的结构及动物生成器做对照。测试固定区块施工顺序，并让两边的世界随机数在每个施工来源区块用同一初态。实际原版的世界随机数还会受探索顺序和运行中的世界更新影响；Quartz 以区块为单位固定初态，让同一存档远离再返回时不会换一批出生记录。沙漠神殿的地下室会生成四个可打开的宝箱，以及压力板和 TNT；红石触发与爆炸还未接入。初始动物群会闲逛、转头并避开地形，模型会随动作改变；羊会吃草，动物位置和已经生成的出生群会随存档保存。目前可近战攻击已实现的动物，部分种类会掉落肉和材料；单机已实现被动补刷、僵尸基础近战与普通骷髅射箭。插入方块的箭会随存档保留。属性变种、其他生物的行为、驯服和繁殖仍有缺口。村庄、海底神殿、废弃矿井和要塞尚未移植。

客户端启动与进入世界时会显示加载画面；进入普通世界时，画面会显示起始区块的准备进度，按 Esc 可取消。探索时，邻近区块在后台生成，客户端分帧构建并上传地形网格；区块编辑仍在游戏线程应用并独立写入存档。

丛林神庙的生成目前只在对照工具中启用。四种朝向的墙体、楼梯、机关方块元数据、两只宝箱和两组发射器战利品会逐区块和原版比对。客户端启用之前，还需要接入这些方块的材质、选取和碰撞、发射器的容器和存档、红石和绊线更新、活塞与箭矢行为，并在两套渲染后端跑完整的神庙场景。

盔甲支持五种材质的装备、护甲值、耐久、减伤与第三人称显示。视频设置可加载使用 OptiFine 格式的兼容后处理包；支持的着色器阶段、缓冲和测试方法见 [光影包说明](src/shader-packs.md)。

「选项 → 视频设置 → 紧凑手持」默认关闭。打开后，第一人称的剑和其他扁平物品使用 Quartz 早期的小模型；方块、第三人称和物品栏的显示不受影响。可用 `xvfb-run -a tests/compact-hand-ui.sh build opengl` 或将末尾改为 `vulkan` 验证开关和重启后的设置。

## 玩家档案和皮肤

启动器默认使用离线档案 `Steve`。可在「玩家档案」添加、切换或移除自己保存的离线昵称；切换会保存在本机，下次启动沿用。离线档案使用 Steve 皮肤，昵称用于单人聊天和连接不要求正版验证的服务器。离线档案不包含 Microsoft 凭据，也不能用于加入要求正版登录的服务器。

需要同步正版档案时，可展开「Microsoft 账号与皮肤」，在「应用配置」中填写 Quartz 自己的 Microsoft Entra 公共客户端应用 ID，也可以通过 `QUARTZ_MICROSOFT_CLIENT_ID` 指定。应用需支持个人 Microsoft 账号、允许设备代码流，并获得 Minecraft Java 游戏服务授权。应用 ID 是公开配置；这里不需要配置应用密钥，也不要填写账号密码。登录授权在微软页面完成。

启动器验证 Java 版游戏资格，读取档案当前的皮肤和披风；可刷新档案或将 PNG 上传到该账号。令牌只在启动器进程内使用。启动游戏时仅传递档案标识与已下载的纹理。未登录或没有可用皮肤时用原版 Steve。游戏内的「选项 → 自定义皮肤」与 1.8.9 一样，控制七个模型图层的显示。

## 本机原版多人游戏

启动 Quartz 后，选择「多人游戏 → 直接连接」，输入 `127.0.0.1:25565` 并加入。也可直接运行：

```bash
build/quartz --opengl --server 127.0.0.1:25565
build/quartz --vulkan --server 127.0.0.1:25565
```

客户端实现了 Java 1.8.9 的协议 47。多人世界、玩家背包与容器由服务器管理，不会写入 Quartz 的单人存档。服务器列表可保存地址、查询版本和在线人数，也可发现原版 LAN 广播。当前支持使用离线认证的本地原版服务器；启动器的微软登录尚未接入多人在线认证。部分方块、实体和特殊容器仍有兼容缺口。如需同机开第二个客户端，可用 `--offline-name LocalGuest` 指定不同的用户名。

多人回归用例通过真实窗口加入原版服务端，操作后用服务端命令检查位置、方块和物品。脚本需要独立的本地测试服务器目录（含 `server.properties`、`server.pid`、`console.log` 和控制台输入管道 `console.in`）；它会创建测试玩家并修改测试世界：

```bash
xvfb-run -a -s '-screen 0 1280x800x24' tests/multiplayer-local-ui.sh build .local/multiplayer-1.8.9 opengl
xvfb-run -a -s '-screen 0 1280x800x24' tests/multiplayer-local-ui.sh build .local/multiplayer-1.8.9 vulkan
```

已实现范围与后续验收项见 [1.8.9 对照清单](docs/vanilla-1.8.9-parity.md)。

## 验证

可用 `bash tests/arrow-parity.sh build` 对照原版箭矢逐 tick 的弹道和插地状态。

`tests/parity.sh` 用原版 JAR 比对碰撞与角度运算。`tests/client.sh` 在 X11 下走实际游戏流程，使用测试纹理验证档案交接、原版式菜单、截图、F5、F3+F4、保存和重开。它不连接微软账号，可用 Xvfb 分别运行两个后端：

```bash
xvfb-run -a -s '-screen 0 1280x800x24' tests/client.sh build build/client-check opengl
MESA_VK_WSI_DEBUG=sw xvfb-run -a -s '-screen 0 1280x800x24' tests/client.sh build build/client-check vulkan
```

`tests/render.sh build opengl` 或 `tests/render.sh build vulkan` 可在 Xvfb 中逐像素检查转视角后的方块选框，覆盖靠近出生点和接近世界边界的同一场景，也会截取第三人称持方块和剑的画面。

普通地形的校验直接运行本机未修改的 1.8.9 JAR，逐区块比较群系、密度、石头和水、表层、洞穴及峡谷。`tests/worldgen-cases.txt` 包含三种普通世界类型、边界坐标和少见群系。世界的渲染、挖掘和重开另由 `tests/normal-world-ui.sh` 覆盖：

```bash
xargs -a tests/worldgen-cases.txt tests/worldgen-oracle.sh --carvers > build/worldgen-parity.bin
build/worldgen-check build/worldgen-parity.bin
xargs -a tests/worldgen-ore-cases.txt tests/worldgen-oracle.sh --ores > build/worldgen-ores.bin
build/worldgen-check build/worldgen-ores.bin
xargs -a tests/worldgen-cases.txt tests/worldgen-oracle.sh --lakes > build/worldgen-lakes.bin
build/worldgen-check build/worldgen-lakes.bin
(cat tests/worldgen-cases.txt; printf '%s\n' '27 default 0 0' '231 default 0 0') |
  xargs tests/worldgen-oracle.sh --dungeons > build/worldgen-dungeons.bin
build/worldgen-check build/worldgen-dungeons.bin
(cat tests/worldgen-cases.txt tests/worldgen-decoration-cases.txt
 printf '%s\n' '0 default 0 0' '1 default 0 0' '27 default 0 0' '231 default 0 0' '0 default -1182 -728') |
  LC_ALL=C.UTF-8 sort -u | xargs tests/worldgen-oracle.sh --decoration > build/worldgen-decoration.bin
build/worldgen-check build/worldgen-decoration.bin
(cat tests/worldgen-cases.txt tests/worldgen-decoration-cases.txt tests/worldgen-decoration-tail-cases.txt
 printf '%s\n' '0 default 0 0' '1 default 0 0' '27 default 0 0' '231 default 0 0' '0 default -1182 -728') |
  LC_ALL=C.UTF-8 sort -u | xargs tests/worldgen-oracle.sh --decoration-tail > build/worldgen-decoration-tail.bin
build/worldgen-check build/worldgen-decoration-tail.bin
xvfb-run -a tests/normal-world-ui.sh build opengl
xvfb-run -a tests/normal-world-ui.sh build vulkan
xvfb-run -a tests/decoration-ui.sh build opengl
xvfb-run -a tests/decoration-ui.sh build vulkan
xvfb-run -a tests/decoration-tail-ui.sh build opengl
xvfb-run -a tests/decoration-tail-ui.sh build vulkan
xvfb-run -a tests/dungeon-ui.sh build opengl
xvfb-run -a tests/dungeon-ui.sh build vulkan
```

单独的矿脉测试关闭原版结构、湖泊和地牢。湖泊测试按 1.8.9 的默认湖泊概率运行原版的水湖、熔岩湖及公共矿脉方法。地牢测试还调用原版地牢生成方法，核对每组 3×3 个相邻区块的方块 ID、元数据、箱子各槽位及附魔、刷怪笼类型。两边使用相同的来源顺序：按区块 X/Z 的奇偶分四轮，同一轮内各来源的写入范围不重叠。缓存淘汰后可以按同一顺序重建，玩家编辑和箱子内容仍独立保存。

基础装饰测试调用原版 JAR 的实际生成器，并按当前移植范围依次执行。版本 5 的测试也调用原版的枯灌木、睡莲、甘蔗、南瓜和仙人掌生成器。两边都跳过依赖跨区块光照的蘑菇放置，但保留原版在该阶段的随机数消耗。此测试不覆盖结构、未移植的群系装饰和沙漠井；小屋、沙漠神殿、地牢的生成及刷怪笼在单机中的行为另有测试。

地下泉用本机 1.8.9 的服务端世界做校验，涵盖竖井、跨区块流动、未加载的相邻区块、水熔岩反应、水源再生和冲掉双层植物。单独的泉测试直接在未装饰地形上运行；版本 6 的区块测试则在仙人掌等阶段之后，接着使用同一个装饰随机数流。版本 6 把生成顺序细分为 16 轮，每次泉更新只开放来源周围固定的 4×4 区块，跨区块改动在缓存重建时也会重放。测试以原版在同一加载范围与顺序下的结果为准。原版任意探索顺序、运行中的延迟流体更新还未复刻。两套渲染后端共用水面角点和流向纹理，`spring` 场景直接从固定种子重建地形，不在存档里预放液体。

```bash
tests/worldgen-oracle.sh --spring-callbacks > build/spring-callbacks.bin
build/worldgen-check build/spring-callbacks.bin
xargs -a tests/worldgen-cases.txt tests/worldgen-oracle.sh --spring-callbacks > build/spring-terrain.bin
build/worldgen-check build/spring-terrain.bin
xargs -a tests/worldgen-spring-population-cases.txt tests/worldgen-oracle.sh --population-springs > build/spring-population.bin
build/worldgen-check build/spring-population.bin
xvfb-run -a tests/liquid-ui.sh build opengl
xvfb-run -a tests/liquid-ui.sh build vulkan
xvfb-run -a tests/liquid-ui.sh build opengl build/spring-opengl spring
xvfb-run -a tests/liquid-ui.sh build vulkan build/spring-vulkan spring
xargs -a tests/worldgen-structure-population-cases.txt tests/worldgen-oracle.sh --population-creatures > build/structure-population.bin
build/worldgen-check build/structure-population.bin
bash tests/creature-parity.sh build
xvfb-run -a bash tests/passive-spawn-ui.sh build opengl
xvfb-run -a bash tests/passive-spawn-ui.sh build vulkan
xvfb-run -a bash tests/zombie-combat-ui.sh build opengl
xvfb-run -a bash tests/zombie-combat-ui.sh build vulkan
build/animal-behavior-test --measure-hostile-ticks
xvfb-run -a tests/swamp-hut-ui.sh build opengl
xvfb-run -a tests/swamp-hut-ui.sh build vulkan
cat tests/worldgen-structure-population-cases.txt tests/worldgen-desert-pyramid-cases.txt |
  xargs tests/worldgen-oracle.sh --population-desert-pyramids > build/desert-pyramid-population.bin
build/worldgen-check build/desert-pyramid-population.bin
xvfb-run -a tests/desert-pyramid-ui.sh build opengl
xvfb-run -a tests/desert-pyramid-ui.sh build vulkan
xargs -a tests/worldgen-jungle-temple-cases.txt tests/worldgen-oracle.sh --population-jungle-temples > build/jungle-temples.bin
build/worldgen-check build/jungle-temples.bin
xargs -a tests/worldgen-frost-cases.txt tests/worldgen-oracle.sh --population-frost > build/frost-population.bin
build/worldgen-check build/frost-population.bin
xvfb-run -a bash tests/frost-generation-ui.sh build opengl build/frost-population-gl
xvfb-run -a bash tests/frost-generation-ui.sh build vulkan build/frost-population-vk
```

版本 10 的新世界在填充末尾生成自然积雪和水面冰。冰雪对照从同种子的原版区块取地形，按同一受控顺序执行已接通的填充阶段，再调用原版 JAR 的降水高度、冻结和积雪方法。六组样本的 54 个区块逐格相同；实窗测试核对两套后端中的同一格自然积雪，以及破坏后保存重进。旧存档保留原有生成版本。冰刺特有装饰、其他部分群系装饰和完整光照传播仍未接通。

雪球可在单机和原版 1.8.9 服务器中右键投掷。生存消耗物品，创造保留；飞行中的单机雪球可保存重进。下面的自动对照运行本机原版客户端 JAR，实窗测试还会启动并关闭独立的本地原版服。

```bash
bash tests/arrow-parity.sh build snowball
QUARTZ_TEST_PORT=25631 xvfb-run -a bash tests/snowball-ui.sh build opengl build/snowball-verify/opengl
QUARTZ_TEST_PORT=25632 xvfb-run -a bash tests/snowball-ui.sh build vulkan build/snowball-verify/vulkan
```

单机可用打火石点燃 TNT 并在引信期间保存重进。联机由原版服处理引爆与伤害，Quartz 按协议 47 同步点燃的方块实体、爆炸粒子、区块变化和推力。

```bash
bash tests/arrow-parity.sh build tnt
xvfb-run -a bash tests/tnt-ui.sh build opengl build/tnt-verify/local-opengl
xvfb-run -a bash tests/tnt-ui.sh build vulkan build/tnt-verify/local-vulkan
QUARTZ_TEST_PORT=25641 xvfb-run -a bash tests/tnt-multiplayer-ui.sh build opengl build/tnt-verify/opengl
QUARTZ_TEST_PORT=25642 xvfb-run -a bash tests/tnt-multiplayer-ui.sh build vulkan build/tnt-verify/vulkan
```

单机石质压力板也可通过红石线点燃 TNT。对照检查包括压力板复查节奏、线的强度与断开、台阶、支撑、负坐标区块边界和向已供电处放置 TNT。实窗用例另外检查联机方块状态和通电时的颜色。

```bash
bash tests/arrow-parity.sh build redstone
xvfb-run -a bash tests/redstone-ui.sh build opengl build/redstone-verify/solo-opengl
xvfb-run -a bash tests/redstone-ui.sh build vulkan build/redstone-verify/solo-vulkan
QUARTZ_TEST_PORT=25643 xvfb-run -a bash tests/redstone-multiplayer-ui.sh build opengl build/redstone-verify/server-opengl
QUARTZ_TEST_PORT=25644 xvfb-run -a bash tests/redstone-multiplayer-ui.sh build vulkan build/redstone-verify/server-vulkan
```

掉落物对照检查复用原版 `uz` 和 `wm`。实窗检查保存后继续等待拾取、入包顺序，以及两名客户端在独立原版服看到物品飞向拾取者。联机用例的逐帧检查需要 FFmpeg 和 Pillow。

```bash
bash tests/arrow-parity.sh build item-drops
for backend in opengl vulkan; do
    xvfb-run -a bash tests/item-drops-ui.sh build "$backend" "build/item-drop-verify/solo-$backend"
    xvfb-run -a bash tests/item-drops-multiplayer-ui.sh build "$backend" "build/item-drop-verify/remote-$backend"
done
```

经验球和经验条验收使用原版 JAR 的经验、物理、掉落回调与熔炉代码；实窗检查单机经验存档及独立原版服的同步。双客户端需要足够宽的 Xvfb 画面，以便分开截取两个窗口。

```bash
bash tests/arrow-parity.sh build experience
xvfb-run -a bash tests/experience-ui.sh build opengl build/experience-verify/solo-opengl
xvfb-run -a bash tests/experience-ui.sh build vulkan build/experience-verify/solo-vulkan
QUARTZ_TEST_PORT=25647 xvfb-run -a -s '-screen 0 1800x600x24' bash tests/experience-multiplayer-ui.sh build opengl build/experience-verify/remote-opengl
QUARTZ_TEST_PORT=25648 xvfb-run -a -s '-screen 0 1800x600x24' bash tests/experience-multiplayer-ui.sh build vulkan build/experience-verify/remote-vulkan
```

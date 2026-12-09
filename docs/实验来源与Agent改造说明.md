# 实验来源与 Agent 改造说明

## 1. 为什么保留来源记录

本次综合实践是在平时实验基础上增量开发。为了避免“新代码看起来像凭空出现”，也为了
答辩时能从旧代码讲到现在的功能，这里记录实验一、实验二人工版和 AI 版的原始位置、
行数与 SHA256。原始文件仍保留在课程资料目录中，本仓库不重复拷贝整份实验提交，避免
把已经提交过的作业再复制一遍。

核验方式（PowerShell）：

```powershell
Get-FileHash "<课程资料目录>\人工编程\实验1_vector\main.cpp" -Algorithm SHA256
```

## 2. 人工编程版（主要复用来源）

| 文件 | 行数 | SHA256 |
| --- | --- | --- |
| `人工编程/实验1_vector/main.cpp` | 462 | `cb72a7545ea60900d1b48f2022fd33f1e5caf161bcebfc1df62b7de0d7b0ea86` |
| `人工编程/实验2_引用重载/main.cpp` | 393 | `eaaea6533bf829529f29e87a980e26d9bafe7f3baafce537d146cd5e957ed2f5` |
| `<实验二提交目录>/人工编程/实验1_类与对象/Student.h` | 73 | `17796fd8b6148e6571d81d50f799f19e499a6a19262b0b8c2502f74ca70af2e7` |
| `<实验二提交目录>/人工编程/实验1_类与对象/Student.cpp` | 250 | `7c7c498c142499104025f59a07547191ccd92956b3e93d9bf1936643a20bbdfb` |
| `<实验二提交目录>/人工编程/实验1_类与对象/main.cpp` | 599 | `38131365d8c3462bf18369e6e16f964a69246fb73873cebaceb57584411ad664` |
| `<实验二提交目录>/人工编程/实验2_运算符重载/main.cpp` | 565 | `5d9bbe671ed1842ca36ed13d20286f4ff3b4b9f4477a442fa028c40533d3b64a` |
| `<实验二提交目录>/人工编程/实验3_继承与多态/main.cpp` | 594 | `51726a4958cca2cb0c0cf6e31d1ebe148c9c58e761e4af05f3e0e736dfef73d2` |

主要复用点：

- `实验1_vector/main.cpp`：`rankByTotal()`、`printRank()` 的 1、1、3 规则；
  `drawHistogram()` 的五档边界。
- `实验2_引用重载/main.cpp`：`analyze()` 的一次遍历多统计。
- `实验1_类与对象/Student.*`：私有数据、构造/析构、`setScore` 校验、只读汇总。
- `实验1_类与对象/main.cpp`：`GradeBook` 的查重、汇总、并列名次。
- `实验2_运算符重载/main.cpp`：`operator<<`/`operator>>` 的字段顺序与链式流。
- `实验3_继承与多态/main.cpp`：`User/StudentUser/TeacherUser` 的抽象基类与虚菜单。

对应的新代码位置、保留/修改原因和验证结果见 `docs/实验复用说明.md`。

## 3. AI 编程版（对照与启发）

| 文件 | 行数 | SHA256 |
| --- | --- | --- |
| `<实验一提交目录>/AI编程/实验1_vector/ai_main.cpp` | 613 | `e2234a9f40559e2c2726d4e1ff7f98222a637865a4bed1e4c40e24a21b9456a3` |
| `<实验一提交目录>/AI编程/实验2_引用重载/ai_main.cpp` | 408 | `95461b4022e94044c5a725f0bc28f7e6dbdaf1a6ed9432531da8460e449debac` |
| `<实验二提交目录>/AI编程/实验1_类与对象/ai_main.cpp` | 196 | `0451f3cf3818eb2be8f60aab21e22b51b9c21bb7f16ad0c3ee428840d5068131` |
| `<实验二提交目录>/AI编程/实验2_运算符重载/ai_main.cpp` | 224 | `54d427d49c66addd400f90dd613e14759141ff467d5f152a3f10e597083b891e` |
| `<实验二提交目录>/AI编程/实验3_继承与多态/ai_main.cpp` | 124 | `91417f6cdb4710cd7a26d50df6352d3337708920a8f43c21bb66bf065297d206` |

AI 版主要用于对照实验要求、检查人工版是否遗漏知识点；正式复用仍以人工版为主。
AI 版没有直接复制进本仓库。

## 4. 本次 Agent 改造的如实说明

- 本分支的新增代码（模型、存储、服务、控制台、HTML 报表、测试、文档）由 Claude Code
  Agent 在Sahier-hao的需求、分工和验收口径指导下生成并迭代。
- Sahier-hao负责：确定六项功能范围、选择复用哪些实验函数、确定统计口径（单科 60 分、
  0 分计入、缺考/未录入排除）、审阅接口和运行结果。
- Agent 负责：把实验逻辑迁移到正式模型、补齐权限/持久化/报表/测试、修复编译与运行
  问题。
- 所有“已验证”的结论都来自实际编译和运行，不是仅凭代码推断：
  - `scripts/build.ps1`：21 个源文件编译成功；
  - `scripts/test.ps1`：120 项检查，0 失败；
  - `scripts/demo.ps1`：真实菜单输入走完六项功能；
  - 三份 HTML 用 Chromium 实际打开并截图核对。
- 原实验人工版和 AI 版均未删除、未改写；本仓库只记录路径和哈希。若课程要求提交
  原实验文件，仍以 `<实验一提交目录>/`、`<实验二提交目录>/` 中的版本为准。

## 5. 答辩时的讲述顺序

1. 先打开 `实验1_vector/main.cpp`，讲 `printRank()` 的 1、1、3 规则；
2. 打开 `实验2_引用重载/main.cpp`，讲 `analyze()` 一次遍历；
3. 打开 `实验1_类与对象/Student.h`，讲封装和 `setScore` 校验；
4. 打开 `实验3_继承与多态/main.cpp`，讲 `User` 虚菜单；
5. 切到本仓库 `RankingService`、`StatisticsService`、`GradeService`、`UserSession`，
   说明保留了什么、为什么必须改；
6. 最后用 `docs/samples/` 的 HTML 和 `docs/验收记录.md` 的数字收尾。

# GradeHub · 学生成绩管理系统

面向对象程序设计（C++）课程实践项目。系统按学生、教师、超级管理员三类角色组织业务，
采用标准 C++11 控制台界面，数据以 UTF-8 文本文件持久化，统计图表由程序生成离线 HTML
（内嵌 SVG），不依赖数据库、浏览器联网或第三方图形库。

## 小组信息

| 成员 | 分工 |
| --- | --- |
| Sahier-hao（Sahier-hao） | （一）3；（二）3、4、5；（四）2；（五）1 |
| 后续模块 | （一）1、2、4、5；（二）1、2、6；（五）2 |
| 后续模块 | （三）1、2、3；（四）1、3；（五）3、4 |

联系邮箱：237527096+Sahier-hao@users.noreply.github.com

## 当前分支实现范围

Sahier-hao负责的六项功能已经落地：

| 分工 | 功能 | 入口 |
| --- | --- | --- |
| （一）3 | 学生查看指定考试各科成绩、总分、平均分 | 学生菜单 1 |
| （二）3 | 教师按考试/学生/科目录入、修正成绩，校验班级与 0–100 | 教师菜单 1 |
| （二）4 | 班级总分/平均分/单科排名，升降序切换，同分 1、1、3 | 教师菜单 2 |
| （二）5 | 班级单科平均、最高、最低、及格率、五档分布 | 教师菜单 3 |
| （四）2 | 离线 HTML 饼图 + 分数段柱状图 + 统计数字 | 教师菜单 4 |
| （五）1 | 个人/班级趋势、两次考试进步榜、趋势 HTML | 教师菜单 5 |

管理员模块、学生信息编辑、批量导入导出、操作日志、多班级横向对比由后续模块实现；本分支
在 `docs/接口契约.md` 中写明了对接方式和待接接口。

## 编译与运行

要求 MinGW-w64 `g++` 在 `PATH` 中（本机为 8.1.0）。

```powershell
cd <仓库根目录>

# 编译
powershell -ExecutionPolicy Bypass -File scripts\build.ps1

# 运行（使用仓库内 data/ 与 reports/）
powershell -ExecutionPolicy Bypass -File scripts\run.ps1

# 验收测试（120 项）
powershell -ExecutionPolicy Bypass -File scripts\test.ps1

# 自动演示（使用 build/demo-run/，不改 data/）
powershell -ExecutionPolicy Bypass -File scripts\demo.ps1
```

首次运行若 `data/` 为空，程序会自动播种演示数据；也可以手动：

```powershell
build\gradehub.exe --seed-only --data-dir data --report-dir reports
```

命令行参数：

```text
--data-dir <目录>     数据目录，默认 data
--report-dir <目录>   报表目录，默认 reports
--seed-only           数据为空时生成演示数据后退出
--help                帮助
```

> Windows 下传给程序的路径建议使用相对 ASCII 路径（如 `data`、`build/demo-run/data`）。
> 程序内部使用宽字符文件 API，但 MinGW 的 `argv` 仍受 ANSI 代码页影响，中文绝对路径
> 作为命令行参数可能失真；脚本已经统一使用相对路径。

## 演示账号

| 账号 | 密码 | 角色 | 说明 |
| --- | --- | --- | --- |
| `t001` | `123456` | 教师 | 王老师，任教软件2601、软件2602 |
| `t002` | `123456` | 教师 | 李老师，只任教软件2601，用于越权演示 |
| `s20260013` | `123456` | 学生 | 学生辛，软件2602 |
| `s20260014` | `123456` | 学生 | 学生壬，软件2602，数学期中未录入 |
| `s20260001` | `123456` | 学生 | Sahier-hao，软件2601 |

演示密码仅用于课程演示，正式部署应改为哈希存储。

## 演示数据

- 两个班：软件2601（5 人）、软件2602（4 人）。
- 两场考试：期中（2026-11-05）、期末（2026-12-20）。
- 三门科目：数学、英语、程序设计基础，单科及格线 60。
- 软件2602 期中数学：学生己 80、学生庚 80、学生辛 59、学生壬未录入。
- 软件2601 期末英语：学生丁缺考。

固定验收口径：

- 软件2602 期中数学：名次 1、1、3；平均分 73.00；及格率 66.7%。
- 学生辛 59→60 后：平均分 73.33；及格率 100%；名次仍为 1、1、3。
- 0 分计入统计；缺考/未录入不计入分母，单独列出。

## 目录结构

```text
data/              演示与运行数据（UTF-8 制表符分隔文本）
docs/              接口契约、实验复用、验收记录、演示步骤、报告、样例
scripts/           编译、运行、测试、演示脚本
src/
  core/            Result、Repository、FileIO、TextUtil
  model/           Student/ClassGroup/Teacher/Subject/Exam/ScoreRecord/Account
  storage/         IDataStore、TextDataStore
  service/         Auth/Grade/Ranking/Statistics/Trend/Report
  view/            ConsoleApp、UserSession、StudentSession、TeacherSession
  data/            DemoData
tests/             acceptance.cpp（120 项检查）
reports/           运行期生成的 HTML（默认不提交）
build/             编译产物与临时测试数据（不提交）
```

## 关键设计

1. **权限在服务层**：学生只能查本人；教师只能操作任教班级；界面选中项不作为授权依据。
2. **成绩修改单入口**：`GradeService::setScore` 统一做班级归属、记录归属、0–100 校验，
   保存失败用快照回滚；不暴露可写成绩引用。
3. **统计口径统一**：`makeDistribution` 一份五档计数，控制台直方图、饼图、柱状图共用。
4. **排名不移动原表**：排名只排序下标，原始学生/成绩顺序不变；升序只反转展示，名次固定。
5. **持久化可往返**：`scores.txt` 新格式 5 列，旧格式 4 列按正常成绩兼容读取。
6. **报表可回看**：HTML 内嵌 SVG，文件名带班级/考试/科目/时间戳，同秒追加序号。

## 文档

- `docs/接口契约.md`：组内公共接口、文件格式、权限矩阵、待联调接口。
- `docs/实验复用说明.md`：原实验文件/函数 → 新代码位置、保留/修改/原因/验证。
- `docs/验收记录.md`：120 项测试、六项功能验收表、实际数字。
- `docs/演示步骤.md`：账号、菜单路径、预期结果。
- `docs/实验来源与Agent改造说明.md`：原实验人工版/AI 版路径、哈希与 Agent 改造标注。
- `docs/综合实践报告-Sahier-hao.md` / `.docx`：按报告模板整理的个人部分。
- `docs/samples/`：修正前/修正后分布报表、趋势报表及截图。

## 分支与合并

- `main`：组内稳定基线（当前为仓库初始化提交）。
- `feature/gradebook-six-features`：Sahier-hao六项功能、测试、文档。
- 合并方式：功能分支通过 Pull Request 合入 `main`，至少一名后续模块审核。

## 已知限制

- 管理员模块尚未接入；管理员账号登录会提示暂未接入。
- 文本存储未做并发文件锁，演示时只运行一个写进程。
- 演示密码为明文，正式环境需改为哈希。
- 报表是静态快照，不随数据变化自动刷新；需要最新结果时重新生成。

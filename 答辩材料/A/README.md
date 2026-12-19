# A 模块答辩材料

本目录只包含 A（@YigariKalpas）实际负责模块的答辩材料，供 #22（设计文档、PPT 与答辩）汇总以及 #11 总进度记录使用；不包含 B/C/D 负责的 LALR、AST、语义、TAC、解释器或页面后续修复内容。

## 文件清单

| 文件 | 用途 |
|---|---|
| `A模块_设计与实现文档.md` | 文档源稿：范围、数据流、算法、实现位置、实测证据、限制、答辩讲稿与问答 |
| `A模块_设计与实现文档.docx` | Word/OOXML 版答辩文档，含 2 张流程图/状态数图与 7 张表格 |
| `A模块_设计与实现文档.html` | 文档的本地 HTML 预览（图片 base64 内联，可打印） |
| `A模块_答辩PPT.pptx` | 10 页 16:9 答辩 PPT |
| `A模块_答辩PPT.html` | PPT 的 HTML 预览 |
| `assets/` | 流水线图、自动机状态数汇总图的 DOT/PNG |
| `tools/build_docs.py` | 从 Markdown 重建 DOCX 与 HTML 预览 |
| `tools/build_pptx.py` | 重建 PPTX 与 HTML 预览 |

## 内容依据

- 依据 `develop` 实际代码与本地实测（2026-12-19；代码快照 `1c03cc4`，其后合入的 PR #51 仅为文档变更）。
- A 主责交付：#6 词法验收与规则实验、#12 自动机图与状态数、#23 自定义 token 与统一编号；#21 回归冻结支持；A 侧补充 #41 测试、#19 页面基础版本 PR #48 及评审协作。
- 实测数据：mini-C 词法规则 22 条（含 2 条 skip），NFA 71 → DFA 28 → 最小化 26；本地默认构建 136/136 单测、CTest 10/10、自检 7/7，教学工具 CTest 12/12，规则实验 6/6，生成物重建逐字节一致。

## 本地重建

需要 Python 3（不依赖 Word/LibreOffice/pandoc）：

```powershell
cd 答辩材料\A
python3 -B -X utf8 tools\build_docs.py
python3 -B -X utf8 tools\build_pptx.py
```

`assets/pipeline.png` 与 `assets/automata-summary.png` 可由对应 DOT 用 Graphviz 重新生成；完整的 NFA/DFA/最小化 DOT/SVG 证据在仓库 `docs/img/lexgen-{nfa,dfa,min}.{dot,svg}`。

## 说明

- DOCX/PPTX 为本地手写 OOXML 包，已做 ZIP、XML、关系文件与 media 引用校验；HTML 预览可直接用浏览器打开。
- 本目录不改变任何既有源码、`specs/`、`gen/` 或测试；最终汇总由 D 在 #22/#11 处理。

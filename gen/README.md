# gen/ —— 生成物目录（提交进仓库）

`mc-gen` 把 `specs/` 的规则编成分析器源码，产物落在本目录（文件名由 A/B 线约定，建议
`lexer.gen.cpp` / `parser.gen.cpp` 与各自表数据）。

## 三条硬规矩

1. **首行必须标注**：`// GENERATED - DO NOT EDIT`（外加生成命令与时间）。
2. **禁止手改**：改 `specs/mini-c.lex` / `specs/mini-c.y` 后重新跑
   `mc-gen specs/mini-c.lex specs/mini-c.y --out gen`。
3. **PR 里 gen/ 有变动时必须说明**：贴出 `specs/` 的对应改动与重新生成的命令输出（README §8.4 检查项）。

## 为什么不忽略它

课程评审要能直接看到"生成器真的生成了分析器"；只提交生成器源码、不留产物，等于把最关键的证据交给老师自己跑。
所以 `.gitignore` **不**忽略 `/gen/`（构建产物 `/build/` 才忽略）。

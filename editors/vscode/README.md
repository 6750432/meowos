# 喵OS MeowLang for VS Code

给喵OS 的 `.meow` / `.miao` 程序一点猫猫颜色喵。

## 安装喵

**方式一：手动复制（最快）**

```bash
cp -r editors/vscode ~/.vscode/extensions/meowos-meowlang-1.0.0
```

然后重启 VS Code 喵。

**方式二：打包成 vsix**

```bash
cd editors/vscode
npx @vscode/vsce package
code --install-extension meowos-meowlang-1.0.0.vsix
```

## 有什么喵

- 关键词、内置喵法、数字、字符串、注释高亮；
- 字符串 `{…}` 里的插值也会高亮；
- 句尾的 `喵` 有单独的颜色；
- `[`、`{`、`(` 自动配对；
- 输入 `如果 … 喵` 后自动缩进喵。

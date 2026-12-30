# 六级词库和 IPA 字体

本目录保存英语六级原始词库和生成脚本。固件实际编译的词库在 `components/ui/apps/vocabulary/`，IPA 字体在 `components/ui/fonts/`。

## 📁 文件清单

| 文件 | 大小 | 说明 |
|------|------|------|
| `CET6_original.json` | 1.5 MB | 原始词库（JSON 格式，保留） |
| `convert_to_embedded.py` | 6.9 KB | JSON 转 C 数组脚本，输出到 `components/ui/apps/vocabulary/` |
| `analyze_phonetic.py` | 3.6 KB | 音标字符分析脚本 |
| `analyze_phonetic_v2.py` | 4.2 KB | 音标字符分析脚本 |
| `ipa_chars_needed.txt` | - | 需要的 IPA 字符列表（运行分析脚本后生成） |

固件内对应文件：

| 文件 | 说明 |
|------|------|
| `components/ui/apps/vocabulary/cet6_vocabulary.h` | C 语言头文件（词库数据） |
| `components/ui/apps/vocabulary/cet6_vocabulary.c` | C 语言源文件（查询接口） |
| `components/ui/fonts/ui_font_ipa_20.c` | IPA 音标字体（LVGL 格式） |
| `components/ui/fonts/ui_font_ipa_20.h` | IPA 字体头文件 |

## 📊 数据统计

### 词库信息
- **来源**: KyleBing/english-vocabulary
- **GitHub**: https://github.com/KyleBing/english-vocabulary
- **单词数量**: 2,078 个
- **格式**: JSON (原始) → C 数组 (转换后)

### 字段说明
每个单词包含：
- `word` - 英文单词
- `phonetic_us` - 美式音标
- `phonetic_uk` - 英式音标
- `meaning` - 中文释义
- `example` - 英文例句
- `example_cn` - 例句中文翻译

### IPA 字体
- **字体大小**: 20px
- **颜色深度**: 1-bit (单色)
- **包含字符**: ASCII (32-127) + 21 个 IPA 字符（完整覆盖词库音标，源字体 Segoe UI）
- **文件大小**: 31 KB

## 🚀 使用方法

### 1. 集成到项目

词库和 IPA 字体已经放在固件目录中，无需再复制。重新生成词库后，确认输出文件位于：

```text
components/ui/apps/vocabulary/cet6_vocabulary.h
components/ui/apps/vocabulary/cet6_vocabulary.c
components/ui/fonts/ui_font_ipa_20.c
components/ui/fonts/ui_font_ipa_20.h
```

### 2. 在代码中使用

```c
#include "cet6_vocabulary.h"
#include "ui_font_ipa_20.h"

// 获取单词
const word_entry_t *word = cet6_get_word_by_index(0);
printf("单词: %s\n", word->word);
printf("音标: %s\n", word->phonetic_us);
printf("释义: %s\n", word->meaning);

// 查找单词
const word_entry_t *found = cet6_find_word("trade");
if (found) {
    printf("找到: %s\n", found->word);
}

// 使用 IPA 字体显示音标
lv_obj_t *label = lv_label_create(parent);
lv_obj_set_style_text_font(label, &ui_font_ipa_20, 0);
lv_label_set_text(label, word->phonetic_us);
```

### 3. 前缀搜索

```c
const word_entry_t *results[10];
uint32_t count = cet6_search_words("tra", results, 10);
for (uint32_t i = 0; i < count; i++) {
    printf("  %s\n", results[i]->word);
}
```

## 💾 Flash 占用

```
词库数据:     ~596 KB
IPA 字体:     ~31 KB
总计:         ~627 KB (Flash 4MB 的 15.3%)

当前固件:     ~943 KB (23%)
+词库+字体:   ~1,570 KB (38.3%)
剩余:         ~2,526 KB (61.7%)

✅ Flash 完全够用！
```

## 🎨 IPA 字符说明

| 字符 | Unicode | 示例单词 | 说明 |
|------|---------|----------|------|
| æ | U+00E6 | cat | 短元音 |
| ð | U+00F0 | this | 浊齿擦音 |
| ŋ | U+014B | sing | 鼻音 |
| ɑ | U+0251 | father | 长元音 |
| ɒ | U+0252 | hot | 短元音 |
| ɔ | U+0254 | door | 长元音 |
| ə | U+0259 | about | 中央元音 |
| ɚ | U+025A | water | 卷舌元音 |
| ɛ | U+025B | bed | 短元音 |
| ɜ | U+025C | bird | 长元音 |
| ɝ | U+025D | bird | 卷舌长元音 |
| ɡ | U+0261 | go | 浊软腭塞音 |
| ɪ | U+026A | bit | 短元音 |
| ʃ | U+0283 | she | 清龈后擦音 |
| ʊ | U+028A | put | 短元音 |
| ʌ | U+028C | cup | 短元音 |
| ʒ | U+0292 | measure | 浊龈后擦音 |
| ˈ | U+02C8 | - | 主重音 |
| ˌ | U+02CC | - | 次重音 |
| ː | U+02D0 | - | 长音 |
| θ | U+03B8 | think | 清齿擦音 |

## 🔧 重新生成

如果需要修改词库或字体，可以使用以下命令：

### 重新生成词库
```bash
python convert_to_embedded.py
# 输出写入 components/ui/apps/vocabulary/cet6_vocabulary.h 与 cet6_vocabulary.c
```

### 重新生成 IPA 字体
```bash
lv_font_conv --bpp 1 --size 20 --no-compress \
  --font segoeui.ttf \
  --symbols "æðŋɑɒɔəɚɛɜɝɡɪʃʊʌʒˈˌːθ" \
  --range 32-127 \
  --format lvgl \
  -o ../components/ui/fonts/ui_font_ipa_20.c

# 生成后需把文件头的
#   #ifdef LV_LVGL_H_INCLUDE_SIMPLE ... #endif
# 改成单行 `#include "lvgl.h"`（ESP-IDF 构建定义了 LV_CONF_INCLUDE_SIMPLE 而非 LV_LVGL_H_INCLUDE_SIMPLE）
```

## 📝 注意事项

1. **字体文件**: 音标字体的 `segoeui.ttf` 取自 Windows 系统字体目录（`C://Windows//Fonts//segoeui.ttf`）；`NotoSansSC-VF.ttf` 用于生成中文 UI 字库
2. **编码**: 所有文件使用 UTF-8 编码
3. **内存**: 词库数据存储在 Flash 中，不占用 RAM；代码里显示音标前会过滤零宽空格 U+200B 并把全角分号 `；` 换成 ASCII `;`（字体未收录全角字符）
4. **更新**: 如需更新词库，只需替换 `CET6_original.json` 并重新运行转换脚本

## 📚 数据来源

- **词库**: [KyleBing/english-vocabulary](https://github.com/KyleBing/english-vocabulary)
- **字体**: IPA 音标用 Segoe UI（Windows 系统字体）；中文 UI 字库用 [Noto Sans SC](https://fonts.google.com/noto/specimen/Noto+Sans+SC)（与思源黑体同源）
- **工具**: [lv_font_conv](https://github.com/lvgl/lv_font_conv)

## ✅ 验证

生成后可以通过以下方式验证：
1. 检查 `cet6_vocabulary.h` 中的单词数量
2. 检查 `ui_font_ipa_20.c` 中是否包含 IPA 字符
3. 在 LVGL 中测试显示音标

---

**词库和字体已准备就绪，可以集成到 FocusTimer 项目中！** 🎉

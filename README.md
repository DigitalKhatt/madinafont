# Madina OpenType variable font
This project is sponsored by [@tarteelAI](https://github.com/TarteelAI) [<img src="https://assets-global.website-files.com/6167e862f6dfba5084eb5554/61680717c50ec79defcdb062_logo-group.svg">](https://www.tarteel.ai/)

## Feature files

Open [features.fea](features.fea) to see the lookup order, profile selection
and justification schedule. Edit the lookup in the file that owns it.
Keep the lookup names and subtable order stable because [parameters.json](parameters.json)
uses both to identify saved adjustments.

| Responsibility | Source |
| --- | --- |
| Decomposition, joining forms and CGJ handling | [joining.fea](joining.fea) |
| Required and optional ligatures | [ligatures.fea](ligatures.fea) |
| Contextual letter forms and swashes | [contextual-forms.fea](contextual-forms.fea) |
| Typed tatweel and width adjustments during shaping | [tatweel.fea](tatweel.fea) |
| Basmala substitutions and spacing | [basmala.fea](basmala.fea) |
| Terminal joins, baselines and reh/waw placement | [cursive.fea](cursive.fea) |
| Advances and spacing before mark attachment, including `isolkern` | [kerning.fea](kerning.fea) |
| Joined small letters, upper and lower vowels, and dot placement | [marks.fea](marks.fea) |
| Parent marks, dependent marks, waqf and interline corrections | [mark-stacking.fea](mark-stacking.fea) |
| Tajweed colors | [tajweed.fea](tajweed.fea) |
| Shrink, stretch and justification alternates | [justification.fea](justification.fea) |
| Kashida selection and expansion | [kashida.fea](kashida.fea) |

The native default anchor functions remain in [madina.cpp](madina.cpp).
The experimental [generated-shrink.fea](generated-shrink.fea) stays outside
the active feature set. Keep the included files beside the entry point when
copying the font.

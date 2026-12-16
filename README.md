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

The experimental [generated-shrink.fea](generated-shrink.fea) stays outside
the active feature set. Keep the included files beside the entry point when
copying the font.

## Default attachments

Keep the point that belongs to a drawing in [glyphs.mp](glyphs.mp).
Use `setMarkAnchor(dotabove,z.mark1);` for a point on a head that moves
with the glyph transform. If the head moves **inside** the drawing, use
the same interpolation as its outline. See `feh.isol` for linear movement
and `qaf.isol` for a fitted point. The engine reads the point from the
current width instance, so do not add the glyph translation again.

| Intrinsic point | Default recipients |
| --- | --- |
| `dotabove` | One, two or three upper dots |
| `dotbelow` | One or two lower dots |
| `vowelabove` | The ordinary `topmarks` row |
| `vowelbelow` | The ordinary `lowmarks` row |

Define which bases and marks attach in [madina.cpp](madina.cpp). The
`Attachments` helper pairs the base and mark calculations for each placement.
In `defaultmarkposition`, use `special` for a mark with its own row. Its members
leave the general rows automatically. Put limited base overrides before the
general rows so other bases keep their fallback.

An explicit lookup or class anchor still takes precedence. Only the default
rows above use these four intrinsic points. Each such row binds the point
name when the lookup is built. Madina releases the binding when the row
is removed. The inspector labels a resolved intrinsic point as
`Glyph anchor group`. A missing point uses the existing geometry calculation.
Editor adjustments in [parameters.json](parameters.json)
offset the result once. A contextual row that also uses `topmarks` keeps its
own calculation. Use [marks.fea](marks.fea) and [mark-stacking.fea](mark-stacking.fea)
for exceptions that depend on surrounding glyphs.

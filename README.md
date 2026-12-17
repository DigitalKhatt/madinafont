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
| Terminal joins and vertical baseline corrections | [cursive.fea](cursive.fea) |
| Default spacing, reh/waw pair corrections and other kerning | [kerning.fea](kerning.fea) |
| Joined small letters, upper and lower vowels, and dot placement | [marks.fea](marks.fea) |
| Parent marks, dependent marks, waqf and interline corrections | [mark-stacking.fea](mark-stacking.fea) |
| Tajweed colors | [tajweed.fea](tajweed.fea) |
| Shrink, stretch and justification alternates | [justification.fea](justification.fea) |
| Kashida selection and expansion | [kashida.fea](kashida.fea) |

The experimental [generated-shrink.fea](generated-shrink.fea) stays outside
the active feature set. Keep the included files beside the entry point when
copying the font.

## Default spacing

`isolkern` skips marks. Its `isolkern.o1` table holds the default adjustments
for isolated and final forms, including alef (+100 FU) and reh/waw (−150 FU).
Reh and waw keep their full advance before a space or at the end of a line.
The reduction applies only before an initial or isolated form.

After cursive attachment, `rehwawhorizontal.entry` adjusts the following
base for specific pairs. A separate pass lets that base also start the
next pair, as in waw followed by alef followed by another base.

## Default attachments

### Landmarks shared by several marks

Declare the drawing's reference points in the `%%beginbody` section of
[glyphs.mp](glyphs.mp), after the outlines and joins are complete. The helpers
in [madina.mp](madina.mp) place them in drawing coordinates. A composite
declares its own landmarks once the parts have been assembled.

| Drawing | Example | Result |
| --- | --- | --- |
| Head near the right edge | `headLandmark(250,200);` | The crown sits 250 FU inside the edge. The dot reference is 200 FU to its right. Use `whatever` for a separate, explicit dot anchor. |
| Bowl that expands around its middle | `bowlLandmark;` | Upper marks keep the neutral design offset from the moving midpoint. |
| Expanding body with an entry join | `bodyLandmark;` | The crown follows 40% of the current advance. |
| Custom crown | `setAnchor(marktop,z1);` | Upper marks follow the given point. Use `setAnchor(dottop,z2);` for a separate dot reference. |

The crown is a reference on the body. The upper anchor adds the usual
clearance and respects the minimum height for its mark class. The upper
dot anchor adds 80 FU to the dot reference. The ordinary lower anchors
use the body's midpoint and depth. Without a landmark, a change to a join
keeps the source body as the reference and follows its translation.

On an attached mark, `markorigin` defines the point that meets the base
anchor. An optional `markslope` defines the vertical movement per unit of
advance from the neutral drawing. See `fatha` for a drop of one FU per
seven FU of added width. Use plain `setAnchor` for these landmarks.

### Small letters and mark stacks

Define the small-letter anchor in the drawing's `%%beginbody`. Use
`smallLetterAnchor(0);` for a standard left join. It places the point
halfway between the neutral and current join. Pass the neutral join's
x coordinate if it starts away from zero, as in `seen.medi.basmala`.

Use `setMarkAnchor(smallletter,z.mark1);` to supply a different point for
all small letters. To override a single class, append the class name.
For example, `smallletter.roundedfilledhigh` in `alef.isol` follows the
moving tip. A drawing without either point uses (0, `smallLetterHeight`)
from [madina.mp](madina.mp). Save the full adjustment
in [parameters.json](parameters.json). A live width instance receives it
once. A separately named variant inherits the source adjustment and may
add its own offset. The contextual `joinedsmallletters` rows remain separate.

When a fatha carries an iqlab meem, the meem stays at the left end while
the stroke extends to the right. The fatha's own attachment to the mark
below it still follows its width and slope.

### Intrinsic points for individual attachment rows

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

For a position that belongs to one vowel on one base, append the mark's
glyph name. For example, `kaf.init.beforemeem` declares
`setMarkAnchor(vowelabove.damma,z.mark1);`. The default lookup collects
these points when the font loads. Only drawings with the point get the
specialized row, and other vowels keep their usual attachment. Give a
moving point the same width interpolation as its drawing. Reload after
adding or removing a point so the lookup coverage is rebuilt.

For hamza below, `@hamzabelowBases` in [contextual-forms.fea](contextual-forms.fea)
defines the non-alef seats for substitution and default attachment. Use
`vowelbelow.hamzabelow` on a drawing that needs its own point. The plain
`hamzabelow` anchor would also change the separate reh/waw attachment.
Move the hamza in the `mark` pass before `defaultmkmk` attaches the kasra.
`hamzabelow.vowel` then applies only the difference from the alef stack.

Define which bases and marks attach in [madina.cpp](madina.cpp). The
`Attachments` helper pairs the base and mark calculations for each placement.
In `defaultmarkposition`, use `special` for a mark with its own row. Its members
leave the general rows automatically. Put limited base overrides before the
general rows so other bases keep their fallback.

An explicit lookup or class anchor still takes precedence. Only the default
rows above use these four intrinsic points. Each such row binds the point
name when the lookup is built. Madina releases the binding when the row
is removed. The inspector labels a resolved intrinsic point as
`Glyph anchor group`. A missing point uses the landmark or fallback calculation.
Editor adjustments in [parameters.json](parameters.json)
offset the result once. A contextual row that also uses `topmarks` keeps its
own calculation. Use [marks.fea](marks.fea) and [mark-stacking.fea](mark-stacking.fea)
for exceptions that depend on surrounding glyphs.

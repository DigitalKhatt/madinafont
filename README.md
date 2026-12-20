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
| Parent marks and dependent marks | [mark-stacking.fea](mark-stacking.fea) |
| Waqf base anchors and final attachment | [waqf.fea](waqf.fea) |
| Tajweed colors | [tajweed.fea](tajweed.fea) |
| Shrink, stretch and justification alternates | [justification.fea](justification.fea) |
| Kashida selection and expansion | [kashida.fea](kashida.fea) |

The experimental [generated-shrink.fea](generated-shrink.fea) stays outside
the active feature set. Keep the included files beside the entry point when
copying the font.

## Default spacing

`isolkern` skips marks. Edit the default adjustments in `isolkern.o1`.
Each reh and waw form has its own value, including the two final reh
forms after beh and seen. Zain uses the corresponding reh body. Keep
the horizontal offset and advance adjustment equal to preserve the join.
The in-word reduction applies only before an initial or isolated form.
Before a word space, `isolkern` calls `isolkern.tailSpace` on the tail.
Reh and waw keep their full advance at line end, before a trailing space
and before a space followed by a verse number.

`isolkern.pairs` applies the alef, reh and waw corrections in one pass
before RTL cursive attachment. After a reh or waw, it calls `rehwawhorizontal.entry`,
`rehwawhorizontal.yehHamza`, `rehwawvertical` and `wawAlef` on the following
base. It also checks an isolated waw before alef and the terminal of a
connected section.

Mark only the glyph being adjusted with an apostrophe in the guard.
DirectWrite can skip a nested adjustment outside that input. Keeping
defaults separate lets a letter belong to two pairs. In تَشْتَرُوا۟ the
waw receives the reh correction, keeps its own spacing before alef
and rises with the alef.

### Alef and lam-alef

In `curs`, `isolkern.o1` shifts the alef and its advance together by
50 FU for upright forms and 10 FU for `alef.fina.lamalef`. This keeps the
preceding join fixed. The guards in `isolkern` skip the exit for isolated
alef before the selected hah and lam forms and for final alef before hamza.

Edit the following base's advance in `alef.pairs` or `lamAlef.pairs`.
The first matching rule in `isolkern.pairs` selects the correction,
skipping marks. For example, after lam-alef the 10 FU exit and the
−110 FU correction on `hamza.isol` give −100 FU with or without a maddah.
The net correction before `meem.init` or `seen.init.beforereh` is −50 FU.

Only isolated alef before `behshape.init` calls `alef.tooth`. It restores
50 FU of space for hamza below after a maddah or a shadda above two or
three dots next to a wasla. Both protections and the base spacing stay
active when an application disables `kern`.

In `kern`, `alef.stacks` handles three in-word exceptions. Wasla needs
space before plain kaf. Hamza above and fatha need room before a heh
with two dots and an upper vowel. Maddah followed by hamza with dammatan
needs a vertical shift on the hamza.

Across a word space, the first matching kaf rule supplies the full
advance correction in FU. Check raised signs before ordinary endings.

| Previous ending | `kaf.init` | `kaf.init.beforelam` |
| --- | ---: | ---: |
| Isolated alef with hamza above and sukun | +275 | 0 |
| Alef with a pause sign and at most one mark before it | +275 | +100 |
| Other lam-alef endings with up to two marks | +50 | −50 |
| Other alef endings with up to two marks | +200 | 0 |

Other initial kaf forms take +200 FU where the general boundary matches.

On the next word's isolated alef, `alef.hamzaBelow` uses the preceding
base and the marks on alef to select a single advance. An adjacent
hamza below and kasra on `alef.isol` normally take +50 FU. After a
base in `@hamzaBelowExit` and a space, the same stack takes +100 FU.
The boundary alone still gives hamza below +50 FU without a kasra.

### Contextual kerning

`kern.context` checks the base being moved. Leave the surrounding letters,
marks and spaces outside the marked input so the other side of the space can
still receive its own correction. Keep the mark filter local to the rule
that needs it.

* `kern.meem` looks through upper vowels. Before a low mark on the selected
  initial forms, or a pause followed by kaf, it restores the 100 FU removed
  by `isolkern.meem`. Turning off `kern` leaves the `curs` default in place.
* `kern.beforeLamOrAya` chooses the full adjustment for isolated heh or
  hamza before lam or a verse number. The ordinary boundary takes 70 FU.
  Dotted heh and hamza with dammatan idgham take 120 FU, including the
  50 FU they would take at an ordinary ending.
* `kern.kaf` checks the preceding ending before falling back to the generic
  pause rule. After dotted heh with an upper mark and a pause, plain kaf
  takes 300 FU and kaf before lam takes 200 FU. In صِدِّيقَةࣱۖ كَانَا the
  heh also takes its own 50 FU.

Use `kern.stackedSpace` for the combined values. The separate
`alef.hamzaBelow` pass checks marks on the next word's alef.

### Reh, zain and waw

Keep the six form defaults and the reviewed base pairs independent of
the vowels. For example, final reh before `kaf.init.beforemeem` takes
−165 FU from the default and −185 FU from the pair. Final waw before
the same kaf takes −155 FU and −195 FU. Both total −350 FU.
Before this kaf, isolated reh totals −300 FU, reh after a beh body
−305 FU and isolated waw −275 FU. Keep the short kaf separate from
the long form selected during justification.
In بِمُزَحْزِحِهِۦ the first zain precedes `hah.init` (−300 FU) and
the second precedes `hah.init.ii` (−325 FU).
Final waw before isolated noon takes −155 FU and +5 FU, including
when justification selects `noon.isol.expa`.
Final waw before `heh.isol` takes −155 FU and −28 FU, including
when the heh carries the two dots of ta marbuta. After
`reh.fina.afterbehshape`, isolated reh takes +85 FU and isolated
waw takes +46 FU on top of the −150 FU default.
For two isolated tails, reh–reh and waw–waw each total −109 FU,
reh–waw totals −81 FU and waw–reh −95 FU. In رِزْقِ the dot above
the second reh makes it zain. That base also takes −150 FU before
qaf, whether qaf is isolated or uses the initial feh body.
Small waw has its own advance. It takes −150 FU
after either waw form. After final waw, its maddah uses a separate
anchor so it needs no extra advance.
The shared classes in [features.fea](features.fea) select the same
forms for spacing and attachment.

For `alef.isol` after waw, `rehwawhorizontal.entry` sets the advance
correction. The `wawAlef` lookup considers only maddah and the small
high rounded zero among the marks. When isolated waw moves 45 FU left
within a word, `wawAlef.afterBase` also reduces its advance by 45 FU
to preserve the preceding gap. It uses the same exit classes as
`isolkern`. A space breaks the match.

| Waw form | Default placement | Special placement |
| --- | --- | --- |
| Final | Move alef 61 FU right | With maddah on waw, move alef only 25 FU right |
| Isolated | Move waw 45 FU left, keeping alef aligned with the next letter | With a rounded zero on alef, leave waw in place and move alef 99 FU right |

At a word boundary the shifts above affect placement only. When another
base or sign in `@spacingEntry` follows alef, apply the shift through
its advance so the following glyphs move with it. After final waw,
`wawAlef.inside` uses −49 FU (12 − 61), and a maddah on waw adds
36 FU back. After isolated waw, `wawAlef.silentInside` shortens the
silent alef advance by 99 FU. This preserves the usual 492 FU between
the origins of alef and `placeofsajdah`.

For a join height, edit the preceding form's table in `rehwawvertical`
in [cursive.fea](cursive.fea). The terminal sets the baseline for the
connected section. More specific joins precede the medial-heh and
general fallbacks.

In بَارِئِكُمْ and مَوْئِلًا the initial tooth carries a hamza below.
`rehwawhorizontal.yehHamza` reserves 110 FU for this stack after a tail.
The ordinary dotted yeh keeps the base pair spacing. Adjust the hamza
relative to the tooth in `rehwaw.hamza`. Its kasra follows in `mkmk`.

For a collision involving a mark, edit its contextual base anchor in
[marks.fea](marks.fea) and the corresponding offset in
[parameters.json](parameters.json). Keep the base advance unchanged.

| Context | Anchor to adjust |
| --- | --- |
| Maddah or open dammatan on final waw before a marked alef | `rehwaw.besideAlef` |
| Maddah on small waw after final waw with damma | `rehwaw.smallWawMaddah` |
| Open kasratan under isolated dal after final reh | `rehwaw.vowel.exceptions`, class `lkasratanidgham` |
| The same marks with room over a bare alef | `rehwaw.overAlef` |
| Fatha or shadda supporting an iqlab stack before alef | `rehwaw.besideAlef` |
| Waqf beside the rounded zero after isolated waw and alef | `waqf.beside` |
| Hamza below a beh body after a tail or below alef after final waw | `rehwaw.hamza` |
| The same hamza with an intervening alef | `rehwaw.hamzaAfterAlef` |
| Hamza under the beh body following final waw and isolated alef | `rehwaw.hamzaAfterWawAlef` |
| Kasra carrying a low meem on heh, hamza, seen or isolated meem after a tail, or on final reh before a space | `rehwaw.vowel.exceptions`, class `kasra` |
| Kasra on the sad body before yeh after final reh, or under the jeem dot after seen–reh | `rehwaw.vowel.exceptions`, class `kasra` |
| Kasratan on teh marbuta after an isolated tail, with waqf sad before a word starting with hamza below | `rehwaw.vowel.exceptions`, class `kasratan` |
| Damma on kaf after seen–reh | `rehwaw.kafDamma` |
| Fatha before kaf–meem after a tail, or a beh body after seen–reh | `rehwaw.fatha` |
| Open kasratan under a dotted beh body after seen–reh | `rehwaw.vowel.afterSeen`, class `lkasratanidgham` |

### Lower marks after reh, zain and waw

Select the lookup for the preceding tail and the marks on the following
base. Each column uses the current width of that base. A missing offset
in `parameters.json` still selects the calculated contextual anchor.

| Tail | Direct lower vowel | Lower dot alone | Lower dot with a vowel |
| --- | --- | --- | --- |
| Isolated | `rehwaw.vowel.isolated` | `rehwaw.dot.isolated` | `rehwaw.stack.isolated` |
| Ordinary final | `rehwaw.vowel.final` | `rehwaw.dot.final` | `rehwaw.stack.final` |
| Final reh after a beh body | `rehwaw.vowel.afterBeh` | `rehwaw.dot.final` | `rehwaw.stack.final` |
| Final reh after seen | `rehwaw.vowel.afterSeen` | `rehwaw.dot.final` | `rehwaw.stack.final` |

Place direct vowels in [marks.fea](marks.fea). In
[mark-stacking.fea](mark-stacking.fea), match the full stack before
the dot-only fallback. The dot and vowel have independent anchors in
the same lookup. In زَوْجِۭ, edit both on `hah.isol` in
`rehwaw.stack.wawJeem`. The small low meem attaches to the positioned
kasra and receives its own offset in `rehwaw.lowerOffsets`.

`rehwaw.dot.open` places the dot in the wider gap below a tooth.
The selector considers the preceding tail and the join out of the tooth.
In وَيَمُدُّهُمْ, `rehwaw.opening` lowers the word-initial waw before
the fatha attaches. The two dots on the plain initial tooth then use
`rehwaw.dot.open`. Keep the opening guards in `isolkern.pairs` and
`positionsmalllowmeemparents` in sync. Internal waw and a lower vowel
under the dots need the original anchors. After an isolated meem across
a space, the lowered waw also moves left to clear the descending stroke.

For a single dot on `behshape.init.beforeyeh` after isolated waw, the dot
uses the opening while the vowel keeps its own `rehwaw.stack.isolated` anchor.
After a shorter final reh following beh, the single dot keeps the same
`rehwaw.dot.final` anchor with or without kasra. Each mark receives one
attachment.

When editing a lower mark, check the ink on both sides. Measure from
the mark to the tail and to the nearer of its own letter and the next
join. Centre it in this gap when there is enough space to keep the mark
clearly associated with its own letter.

With an intervening alef, the exact final-tail, fatha, alef and plain
initial beh sequence uses `rehwaw.alefBeh.final` for the dot and kasra.
The dot moves before the kasra attaches. Other matching beh forms and
stacks with shadda use the kasra offset in `rehwaw.lowerOffsets` instead.

### Word spaces after reh, zain and waw

The `isolkern` guard calls `isolkern.tailSpace` only when a space
follows the tail. Each inner lookup reduces placement and advance by
the same amount, keeping the join fixed and the space available for
justification. Line endings and spaces before verse numbers keep the
full advance.

| Tail | Ordinary entry · `adjust` | Hah, ain, kaf · `open` | Restricted · `limited` | Another tail · `short` |
| --- | ---: | ---: | ---: | ---: |
| Final reh | −215 | −255 | −135 | −75 |
| Final reh after seen | −235 | −255 | −135 | −75 |
| Final reh after a beh body | −175 | −210 | −90 | −75 |
| Isolated reh | −110 | −180 | −110 | −25 |
| Final waw | −215 | −255 | −120 | −75 |
| Isolated waw | −165 | −180 | −110 | −75 |

Values are in FU. The first matching rule wins. Waqf and iqlab block
the adjustment. Plain `hah.init` has room under its head even with a
lower mark. Other initial hah forms and all initial meem forms use
`limited` with a lower mark. A low vowel on initial lam allows `short` after
plain final tails and reh after seen. Other low marks on the next
base keep the full space.

Dammatan stacks generally take `limited`, with extra protection on
isolated waw. The narrower entries `behshape.init.beforebeh` and
`meem.init.beforehah` also use `limited`. Reh after a beh body uses
`limited` before initial kaf and keeps the full advance before
`fehshape.init` to preserve interline clearance on page 234.
The smaller reduction before another tail also protects page 123.

When changing these values, compare the 1441 body gaps and check the
full ink on both sides of the space. The spacing probe in
`tools/artifact2font` measures the remaining horizontal travel to a
10 FU ink gap. Reserve at least 55 FU of that travel for word spaces
being tightened, including in recombinations of complete words.

## Default attachments

### Dots and their vowels

Each row in `dotRows` in [madina.cpp](madina.cpp) declares the dot, its
side and the eligible bases. This supplies the `defaultdotmarks` rows and
the dot classes used by substitutions and mark filtering. For a correction
shared by all occurrences, adjust the corresponding row on the base.
Use `dotabove` or `dotbelow` in the drawing for a point that moves with
the outline.

In [marks.fea](marks.fea), `positionmarkdots` moves a dot before a vowel
attaches to it. The two `defaultmarkdotmarks` lookups in
[features.fea](features.fea) run separately because lower vowels need a
filter that skips upper marks.

When a dot and a lower vowel both need their own base anchor, edit the
pair in [mark-stacking.fea](mark-stacking.fea). The reh/waw rules take
precedence. Otherwise `jeem.stack` handles isolated and final jeem, with
separate saved offsets per base. Only final jeem permits a shadda between
the dot and the vowel. Finish these attachments before small low meem.

### Fatha length and placement

`fatha.width` in [tatweel.fea](tatweel.fea) selects the stroke length
from the available room over the base, its dots and the adjacent forms.
The original stroke is about 232 FU wide. Adding 3/8, 5/8 or one nuqta
on its existing axis gives about 278, 309 or 355 FU of ink. The advance
stays zero. The original stroke remains available in tight groups, under
iqlab and in the basmala. Explicit `cv01` widths and the earlier
extension over the Allah ligature take precedence.

Native layout groups `fatha.width` with `mark` so it can skip this
zero-advance substitution while measuring a line. The final shaping
pass fits the stroke before positioning its anchors. For OpenType
export, `Madina::prepareAnchorResolution` moves these substitutions
to `rclt` because DirectWrite runs `mark` only for positioning.

For a fatha on the body, edit the usual upper anchor or `fatha.opening`
in [marks.fea](marks.fea). For a stroke carried by dots, shadda or hamza,
edit the mark-to-mark row selected in [mark-stacking.fea](mark-stacking.fea).
The rows `fatha.over`, `fatha.beside`, `fatha.high` and `fatha.inset`
each attach the stroke once. The stroke grows to the right, so its
attachment follows its centre while iqlab stays at the left end.

### Waqf signs

The drawings in [glyphs.mp](glyphs.mp) supply both ends of the attachment.
`pauseLandmark` sets the ending's `pauseAnchor` relative to its left edge
and baseline. A longer right join leaves that edge in place. On alef the
height follows the moving tip. `pauseSign` sets the optical point
`pauseAnchor_mark` on the sign relative to its lower left corner.

`waqf.base` in [waqf.fea](waqf.fea) first handles three endings that
use the sign origin. Hamza uses one point for all signs. The lam-alef and
kaf–meem drawings also have a separate point for wide signs, and kaf–meem
has a point for qaf. The second row covers all final and isolated forms,
small waw and small yeh, including a numeric fallback for forms without
a drawn landmark.

`waqf.context` runs last in `mkmk`. Only the pause is marked as input.
The first matching context can keep the base position, select another
base anchor, or attach to the preceding mark through `waqf.stack`.
Use `pauseAbove` on the supporting mark. Where a tall lam or qaf needs
the sign farther left, `waqf.stackLeft` reads the point supplied by
`pauseLeft`. On a fatha its point follows the middle of the sloping
stroke. An alef with maddah carries the pause above it. A yeh
with maddah before hamza and damma leaves room to attach to the damma.

Adjust the selected attachment in the editor. Saved offsets in
[parameters.json](parameters.json) apply to that anchor. Check the
other endings that share it at natural, stretched and reduced widths.
Keep line spacing corrections out of these word-level rules.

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
`smallLetterAnchor(0);` for a standard left join. It defines two points.
`smallletter` stays at the connection (x = 0 after the drawing is placed).
`joinmidpoint` follows half the left extension for uneven joins and paired
signs. Pass the neutral join's x coordinate if it starts away from zero,
as in `seen.medi.basmala`.

The incoming mark origin accounts for the natural space reserved by
`leftexpand`. When the reservation changes, the `joinedOrigin` rows in
[marks.fea](marks.fea) reuse the editable default base point with a
different mark origin. Neither point depends on the justification policy.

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

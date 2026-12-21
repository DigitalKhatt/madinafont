%% Copyright (c) 2020-present DigitalKhatt contributors
%% SPDX-License-Identifier: OFL-1.1
%% See LICENSE in this directory for the full license text.

nametable.familyName := "DigitalKhatt New Madina";
nametable.copyright := "Copyright (c) 2020-present DigitalKhatt contributors";
lineheight := 88;
penwidth := 88;
joinvector := ljoinvector := rjoinvector := (16,lineheight);
nuqta := 1.4penwidth;
% Shaping profile, independent of export format and isForCoreText.
% The portable profile omits the justification character variants.
string fontProfile; fontProfile := "justification";
% Enable the historical CoreText workaround for unjustified layout.
boolean isForCoreText; isForCoreText := false;
defAxis("scaleX","SCLX",50,100,200,"params100");
boolean axes[]justificationOnly;
axes[number_of_axes-1].justificationOnly := true;
boolean useColoredAya;useColoredAya:=false;

% Three artwork widths relative to the approved drawing, in font units.
% The entry stroke uses righttatweel independently of the bowl or tail.
def bodyWidths(expr narrow,wide) =
  save minA,maxA,params;
  minA0 := narrow / nuqta;
  maxA0 := wide / nuqta;
  glyphParamRange[0] := (minA0,maxA0);
  params0 := max(minA0,min(maxA0,lefttatweel));
enddef;

% endchar rounds a joined glyph's left bearing. Round the neutral bearing
% only, so fractional changes to the body survive at every join length.
def finishBodyWidth =
  if (vmfGlyphDepth = 1) and (known rightanchor) and (params0 <> 0):
    save bodyLeft;
    bodyLeft := -round(-xpart ulcorner currentpicture + leftbearing - params0*nuqta) - params0*nuqta;
    charwd := xpart rightanchor - bodyLeft;
    tr_ := tr_ shifted (-bodyLeft,0);
  fi
enddef;

% Drawing coordinates before endchar aligns the glyph. For a joined form
% the advance ends at the entry join, which can be inside the ink.
vardef bodyRight =
  if known rightanchor: xpart rightanchor
  else: xpart urcorner currentpicture + rightbearing fi
enddef;
vardef bodyLeft =
  if known rightanchor: -round(-xpart ulcorner currentpicture + leftbearing)
  else: xpart ulcorner currentpicture - leftbearing fi
enddef;

% The end of the head supports the vowels and, optionally, a row of dots.
% Composite drawings declare their own landmarks after assembling the parts.
def headLandmark(expr inset, dotshift) =
  if vmfGlyphDepth = 1:
    save crown; pair crown;
    crown := (bodyRight - inset, ypart urcorner currentpicture);
    setAnchor(marktop,crown);
    if known dotshift: setAnchor(dottop,crown + (dotshift,0)); fi
  fi
enddef;
def bowlLandmark =
  if vmfGlyphDepth = 1:
    setAnchor(bowlcenter,(0.5[bodyLeft,bodyRight],ypart urcorner currentpicture));
  fi
enddef;
def bodyLandmark =
  if vmfGlyphDepth = 1:
    setAnchor(marktop,(0.4[bodyLeft,bodyRight],ypart urcorner currentpicture));
  fi
enddef;

% endchar moves the connection to x = 0. Ordinary small letters stay
% there. Uneven joins use the midpoint of the left extension instead.
smallLetterHeight := 250;
def smallLetterAnchor(expr neutralJoinX) =
  if vmfGlyphDepth = 1:
    setMarkAnchor(smallletter,(xpart leftanchor, smallLetterHeight));
    setMarkAnchor(joinmidpoint,(0.5[neutralJoinX,xpart leftanchor], smallLetterHeight));
  fi
enddef;

% Pause signs sit at the open end of a word. The left ink edge stays
% on the same side as the join grows. A tall stem carries the sign up.
vardef pauseOrigin = (bodyLeft,-ypart tr_) enddef;
def pauseLandmark(expr offset) =
  if vmfGlyphDepth < 2:
    setMarkAnchor(pauseAnchor,pauseOrigin + offset);
  fi
enddef;
def pauseAbove(expr offset) =
  setMarkAnchor(pauseAnchor,ulcorner currentpicture + offset);
enddef;
def pauseLeft(expr offset) =
  setMarkAnchor(waqf.stackLeft_pauseAnchor,ulcorner currentpicture + offset);
enddef;
def pauseSign(expr offset) =
  setMarkAnchor(pauseAnchor_mark,llcorner currentpicture + offset);
enddef;

pair bowlPause; bowlPause := (115,720);
pair teethPause; teethPause := (95,655);
pair tailPause; tailPause := (265,765);
pair yehPause; yehPause := (100,830);
pair shortYehPause; shortYehPause := (100,740);
pair noonAfterBehPause; noonAfterBehPause := (95,735);

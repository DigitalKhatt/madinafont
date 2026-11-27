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

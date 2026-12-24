#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <regex>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>

#include "digitalkhatt/geometry/geometry.h"
#include "digitalkhatt/project/FontProfile.h"
#include "digitalkhatt/project/GlyphSources.h"
#include "GlyphVis.h"
#include "LookupPatterns.h"
#include "MPFont.h"
#include "madina.h"

namespace fs = std::filesystem;
using digitalkhatt::project::FontProfile;
using digitalkhatt::project::ScopedFontProfile;

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

// Inspect the solved knots, including the upper end of the diagonal join.
// A rounded metric alone can hide a fractional shift of the entire contour.
static void checkEntryJoin(const GlyphVis& glyph) {
  const Point entry = glyph.getAnchor("rtlautocursive", GlyphVis::AnchorType::EntryAnchorRTL);
  const auto hasKnot = [&](Point point) {
    for (auto* part = glyph.mpPath(); part; part = part->nextPaint()) {
      auto* knot = part->path;
      if (!knot) continue;
      do {
        if (std::abs(knot->x_coord - point.x()) < 0.001 &&
            std::abs(knot->y_coord - point.y()) < 0.001) return true;
        knot = knot->next;
      } while (knot && knot != part->path);
    }
    return false;
  };
  if (glyph.width != entry.x() || !hasKnot(entry) || !hasKnot(entry + Point(16, 88)))
    throw std::runtime_error("Cursive entry, advance and contour disagree for " + glyph.name);
}

static std::string read(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) throw std::runtime_error("Cannot read " + path.string());
  return {std::istreambuf_iterator<char>{file}, {}};
}

static void initialize(MPFont& font, const fs::path& project, std::string glyphOverride = {}) {
  const fs::path resources{MADINA_METAFONT_RESOURCES};
  font.initialize("MPGUI:=1;" + read(resources / "mfplain.mp") +
      read(resources / "mpost.mp") + read(resources / "vmf.mp") + read(project), project);
  auto sources = digitalkhatt::project::ProjectGlyphSources::load(project);
  if (!glyphOverride.empty()) {
    // The range test replaces glyphs.mp in memory, preserving the rest of the project.
    const auto file = std::ranges::find(sources.files, "glyphs.mp", &digitalkhatt::project::GlyphSourceFile::relativePath);
    require(file != sources.files.end(), "Missing glyphs.mp in the test project");
    file->document = digitalkhatt::project::GlyphSourceDocument::parse(std::move(glyphOverride));
  }
  sources.registerWith(font);
}

// Clip the convex ink pieces above the top of a known cursive stroke for the shoulder proof.
static geometry::GeometrySet inkAbove(const geometry::GeometrySet& glyph, double y) {
  geometry::PolySet pieces;
  for (const auto& poly : glyph.polys()) {
    geometry::Poly clipped;
    auto previous = poly.back();
    for (const auto point : poly) {
      if ((previous.y < y) != (point.y < y))
        clipped.push_back(previous + (point - previous) * ((y - previous.y) / (point.y - previous.y)));
      if (point.y >= y) clipped.push_back(point);
      previous = point;
    }
    if (clipped.size() >= 3) pieces.push_back(std::move(clipped));
  }
  return geometry::GeometrySet(std::move(pieces));
}

static void checkMarkScheduling(OtLayout& layout) {
  const auto& features = layout.allFeatures;
  const auto* expected = layout.isExtended() ? "mark" : "rclt";
  auto* stroke = layout.lookups.at(layout.lookupsIndexByName.at("fatha.width"));
  require(stroke->isGsubLookup() && stroke->feature == expected &&
              features.at(expected).contains(stroke) &&
              !features.at(layout.isExtended() ? "rclt" : "mark").contains(stroke),
          "Mark width must run once, on final native shaping and in exported rclt");
  auto* base = layout.lookups.at(layout.lookupsIndexByName.at("waqf.base"));
  require(features.at("mark").contains(base) && !features.at("rclt").contains(base),
          "The mark positioning feature must retain the waqf anchors");
}

static void checkFeatureJustification(const fs::path& project) {
  MPFont font;
  initialize(font, project);
  OtLayout layout(&font, true, true);
  layout.useNormAxisValues = false;
  layout.loadLookupFile("features.fea");
  checkMarkScheduling(layout);

  const std::unique_ptr<hb_font_t, decltype(&hb_font_destroy)> measurementFont(layout.createFont(1), hb_font_destroy);
  const std::unique_ptr<hb_buffer_t, decltype(&hb_buffer_destroy)> buffer(hb_buffer_create(), hb_buffer_destroy);
  const hb_feature_t withoutMarks[] = {
      {HB_TAG('m', 'a', 'r', 'k'), 0, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END},
      {HB_TAG('m', 'k', 'm', 'k'), 0, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END}};
  const auto advance = [&](std::u16string_view text, const hb_feature_t* features, unsigned count) {
    hb_buffer_reset(buffer.get());
    hb_buffer_set_direction(buffer.get(), HB_DIRECTION_RTL);
    hb_buffer_set_script(buffer.get(), HB_SCRIPT_ARABIC);
    hb_buffer_set_language(buffer.get(), hb_language_from_string("ar", -1));
    hb_buffer_add_utf16(buffer.get(), reinterpret_cast<const uint16_t*>(text.data()), static_cast<int>(text.size()), 0, -1);
    hb_shape(measurementFont.get(), buffer.get(), features, count);
    unsigned glyphCount = 0;
    const auto* positions = hb_buffer_get_glyph_positions(buffer.get(), &glyphCount);
    int total = 0;
    for (unsigned i = 0; i < glyphCount; ++i) total += positions[i].x_advance;
    return total;
  };
  // These source excerpts exercise the alef, yeh-body, and hamza-below kerning.
  for (const auto* text : {u"ٱمْرَا\u034Fٔ\u034Fَةࣱ", u"وَا\u034Fٔ\u034Fَيَّدْنَٰهُ", u"مَعَكُمْ إ\u034Fِنَّمَا"})
    require(advance(text, nullptr, 0) == advance(text, withoutMarks, 2),
            "Mark attachment must preserve the line advance");

  // The reh receives a pair correction from waw and still kerns the following meem.
  const auto textWidth = [&](std::u16string_view text) { return advance(text, nullptr, 0); };
  require(textWidth(u"وَرَمَا") - textWidth(u"وَرَ") == textWidth(u"رَمَا") - textWidth(u"رَ"),
          "A pair correction must leave the next tail available for its own spacing");
  require(textWidth(u"ذِكْرِكُمْ") == textWidth(u"ذِكْرُكُمْ"),
          "Final reh must use the same kaf-meem spacing across kasra and damma");
  require(textWidth(u"يَبْلُوَكُمْ") == textWidth(u"يَبْلُوكُمْ"),
          "Waw and kaf-meem must use the same spacing with and without fatha");
  const auto checkPair = [&](const char16_t* first, const char16_t* second, int kern) {
    for (const auto* vowel : {u"", u"ِ", u"َ", u"ُ", u"ْ"}) {
      const auto prefix = digitalkhatt::TextString(first) + vowel;
      require(textWidth(prefix + second) == textWidth(prefix) + textWidth(second) + kern,
              "Reh and waw pair spacing must be independent of vowels");
    }
  };
  checkPair(u"عر", u"ضون", -300);
  checkPair(u"عر", u"ض", -350);
  checkPair(u"عر", u"عُونَ", -300);
  checkPair(u"بر", u"مِنْ", -300);
  checkPair(u"بر", u"د", -250);
  checkPair(u"بر", u"كا", -350);
  checkPair(u"ر", u"كا", -445);
  checkPair(u"ر", u"كُم", -300);
  checkPair(u"طير", u"كُم", -305);
  checkPair(u"و", u"كُمْ", -275);
  checkPair(u"ضر", u"عُونَ", -325);
  checkPair(u"صر", u"خِكُمْ", -385);
  checkPair(u"بر", u"ضَىٰ", -325);
  // The two zains in بِمُزَحْزِحِهِۦ precede different hah forms.
  checkPair(u"مز", u"حْزِحِهِۦ", -300);
  checkPair(u"حز", u"حِهِۦ", -325);
  checkPair(u"بر", u"كين", -250);
  checkPair(u"شر", u"كين", -300);
  checkPair(u"صر", u"منها", -300);
  checkPair(u"صر", u"كُمْ", -300);
  checkPair(u"صر", u"خه", -350);
  checkPair(u"شر", u"ك", -250);
  checkPair(u"صر", u"ف", -250);
  checkPair(u"ضر", u"ب", -350);
  checkPair(u"خنز", u"ير", -203);
  checkPair(u"ٱشْتَر", u"وُا۟", -104);
  checkPair(u"ٱشْتَر", u"ر", -40);
  checkPair(u"لو", u"ن", -150);
  checkPair(u"لو", u"ة", -183);
  checkPair(u"لو", u"كلْ", -400);
  checkPair(u"لو", u"كُم", -350);
  checkPair(u"و", u"تَوَكَّلْ", -150);
  checkPair(u"و", u"د", -150);
  checkPair(u"و", u"يَنصُرْكُمْ", -150);
  checkPair(u"و", u"يُسَٰرِعُونَ", -137);
  checkPair(u"ر", u"مَا", -145);
  checkPair(u"و", u"مَا", -135);
  // The initial tooth needs room for hamza below after a tail (pages 8 and 300).
  checkPair(u"ر", u"ي\u034Fٔ\u034Fِكُمْ", -145 + 110);
  checkPair(u"مو", u"ي\u034Fٔ\u034Fِلࣰا", -155 + 110);
  checkPair(u"ر", u"يِكُمْ", -145);
  checkPair(u"مو", u"يِلࣰا", -155);
  // Zain shares the reh body and must also kern the following qaf.
  checkPair(u"ر", u"ر", -89);
  checkPair(u"ر", u"زْقِ", -89);
  checkPair(u"ز", u"ق", -150);
  checkPair(u"ز", u"قْنَٰهُمْ", -150);
  checkPair(u"ر", u"و", -81);
  checkPair(u"و", u"ر", -95);
  checkPair(u"و", u"و", -109);
  require(textWidth(u"وُۥدَ") == textWidth(u"وُ") + textWidth(u"ۥدَ") - 150,
          "Small waw must retain its own exit spacing after isolated waw");
  require(textWidth(u"لوُۥنَ") == textWidth(u"لوُ") + textWidth(u"ۥنَ") - 150 &&
              textWidth(u"لوُۥٓا۟") == textWidth(u"لوُۥا۟"),
          "Small waw after final waw must keep its spacing with or without maddah");
  const hb_feature_t withoutKern{HB_TAG('k', 'e', 'r', 'n'), 0, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END};
  const auto checkWawAlef = [&](const char16_t* text, int expectedWidth, int wawX, int alefX, int height = 0) {
    require(textWidth(text) == expectedWidth && advance(text, &withoutKern, 1) == expectedWidth,
            "Waw and alef must retain the same advance across marks");
    unsigned count = 0;
    const auto* info = hb_buffer_get_glyph_infos(buffer.get(), &count);
    const auto* positions = hb_buffer_get_glyph_positions(buffer.get(), nullptr);
    bool waw = false, alef = false;
    for (unsigned i = 0; i < count; ++i) {
      const auto& name = layout.glyphNamePerCode.at(info[i].codepoint);
      if (name == "waw.isol" || name == "waw.fina")
        waw = positions[i].x_offset == wawX && positions[i].y_offset == height;
      if (name == "alef.isol")
        alef = positions[i].x_offset == alefX && positions[i].y_offset == height;
    }
    require(waw && alef, "Unexpected waw or alef placement");
  };
  const int finalWidth = textWidth(u"لو") + textWidth(u"ا") - 155 + 12;
  for (const auto* text : {u"لوا", u"لُوا۟", u"لَوْا۟"}) checkWawAlef(text, finalWidth, -155, 61);
  checkWawAlef(u"لُوٓا۟", finalWidth, -155, 25);
  // Within a word the next base follows the alef, including across marks.
  for (const auto* suffix : {u"ابٌ", u"انٌ", u"آءُ"}) {
    const int continued = finalWidth + textWidth(suffix) - textWidth(u"ا");
    const auto text = digitalkhatt::TextString(u"لُوَ") + suffix;
    checkWawAlef(text.c_str(), continued - 61, -155, 50);
  }
  checkWawAlef(u"لُوٓابٌ", finalWidth + textWidth(u"ابٌ") - textWidth(u"ا") - 25, -155, 50);
  const int isolatedWidth = textWidth(u"و") + textWidth(u"ا") - 135 + 60;
  for (const auto* text : {u"وا", u"وَا"}) checkWawAlef(text, isolatedWidth, -180, 0);
  for (const auto* text : {u"وا۟", u"وٓا۟"}) checkWawAlef(text, isolatedWidth, -135, 99);
  // Keep the same alef–sajdah spacing when the silent alef moves towards waw.
  const int withSajdah = isolatedWidth + textWidth(u"ا۩") - textWidth(u"ا");
  checkWawAlef(u"وا۩", withSajdah, -180, 50);
  for (const auto* text : {u"وا۟۩", u"وٓا۟۩"}) checkWawAlef(text, withSajdah - 99, -135, 50);
  // Moving waw towards alef must leave the preceding base gap intact.
  checkWawAlef(u"عَدُوࣰّا", textWidth(u"عَدُ") + 80 + isolatedWidth - 45, -180, 0);
  checkWawAlef(u"هُزُوࣰاۖ", textWidth(u"هُزُ") - 165 + isolatedWidth - 45, -180, 0);
  checkWawAlef(u"دَوَا", textWidth(u"دَ") + 80 + isolatedWidth - 45, -180, 0);
  checkWawAlef(u"دَ وَا", textWidth(u"دَ ") + isolatedWidth, -180, 0);
  require(textWidth(u"أَوَّابٌ") == textWidth(u"أَوَّ") + textWidth(u"وَّابٌ") - textWidth(u"وَّ") - 45,
          "An isolated waw moving towards alef must preserve the preceding alef gap");
  checkWawAlef(u"رَوَا", textWidth(u"رَ") - 81 + isolatedWidth - 45, -180, 0);
  checkWawAlef(u"رُوا۟", textWidth(u"رُ") - 81 + isolatedWidth, -135, 99);
  // Page 7 line 6. The waw receives the preceding reh's pair correction,
  // starts the next pair, and rises together with the silent alef.
  const int afterReh = textWidth(u"تَشْتَرُ") - 150 + 46;
  checkWawAlef(u"تَشْتَرُوا۟", afterReh + isolatedWidth, -135, 99, 62);
  for (const auto* text : {u"يَبْلُوكُمْ", u"يُشْرِكُونَ", u"لَوْ كَانَ", u"بِسُورَةࣲ", u"بَارِي\u034Fٔ\u034Fِكُمْ", u"سُوٓءِۭ"})
    require(textWidth(text) == advance(text, &withoutKern, 1),
            "Reh and waw spacing must come from the defaults and base pairs alone");
  const auto checkTailSpace = [&](const char16_t* tail, const char16_t* following, int kern) {
    const auto prefix = digitalkhatt::TextString(tail) + u" ";
    const int separate = textWidth(tail) + textWidth(u" ");
    require(textWidth(prefix) == separate, "A trailing space alone must retain the full tail advance");
    require(textWidth(prefix + following) == separate + textWidth(following) + kern,
            "Unexpected kerning across a word space");
  };
  // Alef boundaries take one net correction, independently of the
  // preceding word's internal spacing. Keep the CGJs from the source.
  checkTailSpace(u"مَا", u"كَمَا", 200);
  checkTailSpace(u"مَا", u"كَانُوا۟", 0);
  // Select the wide kaf directly, independently of the line's justification choices.
  const hb_feature_t wideKaf[] = {
      {HB_TAG('s', 's', '0', '1'), 1, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END}, withoutKern};
  for (const auto* text : {u"مَا كَمَا", u"بِمَا كَانُوا۟"})
    require(advance(text, wideKaf, 1) == advance(text, wideKaf, 2),
            "Wide kaf after alef and a space must keep its natural advance");
  checkTailSpace(u"إ\u034Fِلَّا", u"كَمَا", 50);
  checkTailSpace(u"إ\u034Fِلَّا", u"كَانُوا۟", -50);
  checkTailSpace(u"بِبَعْضِهَاۚ", u"كَذَٰلِكَ", 275);
  checkTailSpace(u"زَكَرِيَّاۖ", u"كُلَّمَا", 100);
  checkTailSpace(u"ٱقْرَا\u034Fٔ\u034Fْ", u"كِتَٰبَكَ", 275);

  // Base spacing belongs to curs, so switching off kern leaves these
  // advances intact even when the two bases are separated by marks.
  const auto checkAlefPair = [&](const char16_t* first, const char16_t* second, int gap) {
    const auto joined = digitalkhatt::TextString(first) + second;
    const auto pairAdvance = [&](const hb_feature_t* features, unsigned count) {
      const auto separate = advance(first, features, count) + advance(second, features, count);
      return advance(joined, features, count) - separate;
    };
    require(pairAdvance(nullptr, 0) == gap && pairAdvance(&withoutKern, 1) == gap,
            "Unexpected alef pair spacing with kern enabled or disabled");
  };
  checkAlefPair(u"ا", u"خرج", 0);
  checkAlefPair(u"ٱ", u"خْرُجْ", 0);
  checkAlefPair(u"أ\u034Fَ", u"خْرَجَ", 0);
  checkAlefPair(u"جا", u"ء", 0);
  checkAlefPair(u"جَا\u034Fٓ", u"ءَ", 0);
  checkAlefPair(u"جَا\u034Fٓ", u"ءُ", 0);
  checkAlefPair(u"لا", u"ء", -100);
  checkAlefPair(u"لَا\u034Fٓ", u"ءِ", -100);
  checkAlefPair(u"لا", u"مر", -50);
  checkAlefPair(u"لأ\u034Fَ", u"مْرُ", -50);
  checkAlefPair(u"لا", u"سر", -50);
  checkAlefPair(u"لأ\u034Fَ", u"سْرَىٰ", -50);
  checkAlefPair(u"لا", u"صل", -50);
  checkAlefPair(u"لإ\u034Fِ", u"صْلَٰحٍ", -50);
  checkAlefPair(u"لأ\u034Fَ", u"صْحَٰبِ", -50);
  checkAlefPair(u"لا", u"ر", 10);
  checkAlefPair(u"ا", u"ر", 90);
  checkAlefPair(u"ا", u"د", 50);
  checkAlefPair(u"جا", u"د", 50);
  checkAlefPair(u"ا", u"۩", 100);
  checkAlefPair(u"ا", u"ن", 50);
  checkAlefPair(u"إ\u034Fِ", u"نَّمَا", 50);
  checkAlefPair(u"ٱ", u"تَّقُوا۟", 100);
  checkAlefPair(u"ٱ", u"ثَّاقَلْتُمْ", 100);
  checkAlefPair(u"ا\u034Fٓ", u"ي\u034Fٔ\u034Fِقَ", 100);

  // RTL attachment carries the terminal's vertical correction back to the initial.
  const auto checkYehJoin = [&](std::u16string_view text, std::string_view initial, int regularY, int expandedY) {
    for (unsigned expanded : {0u, 1u}) {
      const hb_feature_t jalt{HB_TAG('j', 'a', 'l', 't'), expanded, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END};
      advance(text, &jalt, 1);
      unsigned count = 0;
      const auto* info = hb_buffer_get_glyph_infos(buffer.get(), &count);
      const auto* positions = hb_buffer_get_glyph_positions(buffer.get(), nullptr);
      bool yeh = false, correctHeight = false;
      for (unsigned i = 0; i < count; ++i) {
        const auto& name = layout.glyphNamePerCode.at(info[i].codepoint);
        if (name == (expanded ? "yehshape.fina.ii.expa" : "yehshape.fina.ii")) yeh = true;
        if (name == initial) correctHeight = positions[i].y_offset == (expanded ? expandedY : regularY);
      }
      require(yeh && correctHeight, "Unexpected join height before final yeh after reh or waw");
    }
  };
  checkYehJoin(u"رَبِّي", "behshape.init.beforeyeh", 124, 124);
  checkYehJoin(u"يَتَوَفَّى", "fehshape.init.beforeyeh", 0, 30);
  checkYehJoin(u"فَتَوَلَّىٰ", "lam.init.beforeyeh", 0, 30);

  // Only a word-initial waw may move into the opening below a plain yeh.
  const auto checkOpeningWaw = [&](std::u16string_view text, int expectedY) {
    textWidth(text);
    unsigned count = 0;
    const auto* info = hb_buffer_get_glyph_infos(buffer.get(), &count);
    const auto* positions = hb_buffer_get_glyph_positions(buffer.get(), nullptr);
    bool found = false;
    for (unsigned i = 0; i < count; ++i) {
      if (layout.glyphNamePerCode.at(info[i].codepoint) != "waw.isol") continue;
      found = true;
      require(positions[i].y_offset == expectedY, "Unexpected isolated waw height before yeh");
    }
    require(found, "Missing isolated waw in opening check");
  };
  checkOpeningWaw(u"وَيَمُدُّهُمْ", -60);
  checkOpeningWaw(u"وَوَيْلٌ", 0);
  checkOpeningWaw(u"وَيِدٌ", 0);

  const auto checkKern = [&](std::u16string_view text, int expected) {
    require(textWidth(text) - advance(text, &withoutKern, 1) == expected,
            "Unexpected contextual kerning");
  };
  checkKern(u"وَإ\u034Fِخْرَاجُ", 0);
  checkKern(u"اكْتُبْ", 0);
  checkKern(u"ٱكْتُبْ", 100);
  // Hamza below can need space at the boundary, under the kasra, or both.
  checkKern(u"إيمان", 0);
  checkKern(u"إ\u034Fِنَّمَا", 50);
  checkKern(u"قُلْ إيمان", 50);
  checkKern(u"قُلْ إ\u034Fِنَّمَا", 100);

  // A single ending takes the combined correction before lam.
  checkKern(u"بَقَرَةࣱ", 50);
  checkKern(u"بَقَرَةࣱ لَّا", 120);
  checkKern(u"كُرْهࣱ لَّكُمْ", 70);
  checkKern(u"شِفَا\u034Fٓءࣱ لِّمَا", 120);
  checkKern(u"بُكْمࣱ فِي", 100);
  checkKern(u"دَكࣰّا", -100);
  checkKern(u"عَهْدَهُۥٓۖ", 50);

  // The kaf advance is independent of the preceding ending's own shift.
  checkTailSpace(u"صِدِّيقَةࣱۖ", u"كَانَا", 200);
  checkTailSpace(u"طَيِّبَةࣰۚ", u"كَذَٰلِكَ", 300);
  checkTailSpace(u"قَبْلُۚ", u"كَذَٰلِكَ", 200);
  checkTailSpace(u"وَدَّ", u"كَثِيرࣱ", 200);
  checkTailSpace(u"يَا\u034Fٔ\u034Fْخُذُ", u"كُلَّ", 100);

  // The filtered meem rule sees through sukun. A pause before kaf
  // needs 100 FU on each side of the space, even with kasra on kaf.
  checkKern(u"رَزَقْنَٰهُمْ قَدْ", 0);
  checkKern(u"رَزَقْنَٰهُمْ يُنفِقُونَ", 100);
  checkKern(u"مِنْهُمْ كِتَٰبٌ", 100);
  checkKern(u"مِنْهُمْۖ كِتَٰبٌ", 200);
  checkKern(u"مَّشْرَبَهُمْۖ كُلُوا۟", 200);

  checkTailSpace(u"رَ", u"مَا", -110);
  checkTailSpace(u"زَ", u"مَا", -110);
  checkTailSpace(u"وَ", u"مَا", -165);
  checkTailSpace(u"بَرِ", u"مَا", -215);
  checkTailSpace(u"لَوْ", u"مَا", -215);
  checkTailSpace(u"سَرَ", u"مَا", -235);
  checkTailSpace(u"خَيْرࣲ", u"مَا", -175);
  checkTailSpace(u"لَوْ", u"كَانَ", -255);
  checkTailSpace(u"وَ", u"خَلَقَ", -180);
  checkTailSpace(u"وَ", u"حِينَ", -110);
  checkTailSpace(u"خَيْرࣲ", u"عِندَ", 0);
  checkTailSpace(u"خَيْرࣲ", u"عَظِيمࣲ", -210);
  checkTailSpace(u"خَيْرࣲ", u"كَثِيرࣲ", -90);
  checkTailSpace(u"بَرِ", u"مِنَ", -135);
  checkTailSpace(u"سَرَ", u"مِنَ", -135);
  checkTailSpace(u"لَوْ", u"مِنَ", -120);
  checkTailSpace(u"بَرِ", u"لِمَن", -75);
  checkTailSpace(u"وَهُوَ", u"عِندَ", 0);
  checkTailSpace(u"لَوْ", u"شِي\u034Fٔ\u034Fْتَ", 0);
  checkTailSpace(u"بَرٌّ", u"مَا", -135);
  checkTailSpace(u"لَوْ", u"بِهِ", 0);
  checkTailSpace(u"رَ", u"رَبِّ", -25);
  checkTailSpace(u"بَرِ", u"وَ", -75);
  checkTailSpace(u"بَرَ", u"بِهِ", 0);
  checkTailSpace(u"رَ", u"إ\u034Fِنَّ", 0);
  checkTailSpace(u"جَرِّۖ", u"مَا", 0);
  checkTailSpace(u"عَدُوࣱّ", u"كَانَ", 0);
  checkTailSpace(u"عَدُوࣱّ", u"مَا", -110);
  checkTailSpace(u"وَٱصْبِرْ", u"فَإ\u034Fِنَّ", 0);

  // Page 507 line 6, using the source text with its CGJs.
  const int width = 16400;
  const LineToJustify line{u"ٱلَّذِينَ ءَامَنُوا۟ ٱتَّبَعُوا۟ ٱلْحَقَّ مِن رَّبِّهِمْۚ كَذَٰلِكَ يَضْرِبُ ٱللَّهُ لِلنَّاسِ ا\u034Fٔ\u034Fَمْثَٰلَهُمْ ۝٣",
                           width, LineJustification::Distribute, LineType::Line};
  const auto& catalog = layout.compiledJustificationCatalog.value();
  const int none = catalog.shrinkPolicyIndex("none");
  const int standard = catalog.shrinkPolicyIndex("standard");
  require(none >= 0 && standard >= 0, "Missing declarative shrink policy");
  const auto shape = [&](const LineToJustify& input, JustStyle style, int shrink) {
    return layout.justifyPage(1, width, {input}, true, false, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES,
                              {JustType::DeclPolicy, style, ShrinkType::None, -1, shrink}, "qpc_v4_layout").front();
  };
  const auto plain = shape(line, JustStyle::None, none);
  const auto compact = shape(line, JustStyle::None, standard);
  const auto fitted = shape(line, JustStyle::XScale, standard);
  require(plain.currentLineWidth > width && compact.currentLineWidth < plain.currentLineWidth,
          "Standard shrinking must shorten this overfull line before XScale");
  require(compact.xscale == 1 && compact.overfull == compact.currentLineWidth - width,
          "No Style must expose the unscaled advance after the shrink features");
  require(fitted.currentLineWidth == compact.currentLineWidth && fitted.renderedOverflow() <= 1,
          "XScale must use the same feature shaping before page fitting");

  // The initial tooth and the isolated bowl belong to different shrink steps.
  const hb_feature_t shrinkSteps[] = {
      {HB_TAG('s', 'k', '0', '1'), 1, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END},
      {HB_TAG('s', 'k', '0', '2'), 1, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END}};
  const digitalkhatt::TextString door = u"بَابٌ";
  const auto natural = textWidth(door);
  const auto first = advance(door, shrinkSteps, 1);
  const auto second = advance(door, shrinkSteps, 2);
  require(natural > first && first > second,
          "Each shrink step must contribute independently");
  for (const auto target : {natural, first, second}) {
    const LineToJustify input{door, target, LineJustification::Distribute, LineType::Line};
    require(shape(input, JustStyle::None, standard).currentLineWidth == target &&
                shape(input, JustStyle::None, none).currentLineWidth == natural,
            "Stop at the first fitting width and honor the none override");
  }
  for (const auto* protectedWord : {u"بَٰرِ", u"رَبٌّ", u"بُو"})
    require(textWidth(protectedWord) == advance(protectedWord, shrinkSteps, 2),
            "Shrinking must preserve space for joined marks, low dots after reh and the join to waw");

  // Check the actual outlines after both mark and mkmk have positioned the stack.
  const auto checkInkGap = [&](const LineLayoutInfo& shaped, const char* first, const char* second, double minGap) {
    // Use the last occurrence of each glyph in reading order.
    std::array<geometry::GeometrySet, 2> ink;
    int pen = 0;
    for (const auto& glyph : shaped.glyphs) {
      pen -= glyph.x_advance;
      const auto& name = layout.glyphNamePerCode.at(glyph.codepoint);
      if (name != first && name != second) continue;
      ink[name == first ? 0 : 1] =
          geometry::buildConvexPartsFromCubics(geometry::getGlyphCubic(layout.getGlyph(glyph)->mpPath()), .1)
              .translated(pen + glyph.x_offset, glyph.y_offset);
    }
    require(!ink[0].empty() && !ink[1].empty(), "Missing glyph in clearance check");
    const auto contact = geometry::getDistance(ink[0], ink[1], 1000).contact;
    if (contact.intersect || contact.depth_or_gap < minGap)
      throw std::runtime_error(std::string("Insufficient clearance between ") + first + " and " + second);
  };
  const auto checkTailGap = [&](const char16_t* word, const char* tail, const char* mark, double minGap = 10) {
    // A full line target can stretch a short word and decompose seen–reh.
    const LineToJustify input{word, textWidth(word), LineJustification::Distribute, LineType::Line};
    const auto natural = layout.justifyPage(1, width, {input}, false, false,
        HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES, {JustType::None, JustStyle::None, ShrinkType::None},
        "qpc_v2_layout").front();
    checkInkGap(natural, tail, mark, minGap);
  };
  checkTailGap(u"وَيَمُدُّهُمْ", "waw.isol", "twodotsdown", 50);
  checkTailGap(u"وَيَمُدُّهُمْ", "behshape.init", "twodotsdown", 50);
  checkTailGap(u"ٱلطَّعَامَ وَيَمْشِي", "meem.isol", "waw.isol", 50);
  checkTailGap(u"بِسُورَةࣲ", "reh.isol", "kasratanidgham");
  checkTailGap(u"بَارِي\u034Fٔ\u034Fِكُمْ", "reh.isol", "hamzabelow", 55);
  checkTailGap(u"مَوْي\u034Fٔ\u034Fِلࣰا", "waw.fina", "hamzabelow", 55);
  checkTailGap(u"طَرَا\u034Fٓي\u034Fٔ\u034Fِقَ", "reh.fina", "kasra");
  checkTailGap(u"بَرَضِيَ", "reh.fina", "kasra");
  checkTailGap(u"سَرَجِيمࣱ", "reh.fina.afterseen", "kasra");
  checkTailGap(u"قَوْمِۭ", "meem.isol", "kasra");
  checkTailGap(u"سُوٓءِۭ", "waw.fina", "smalllowmeem");
  checkTailGap(u"فُرُشِۭ", "reh.fina", "smalllowmeem");
  checkTailGap(u"قَالُوٓا۟", "alef.isol", "maddahabove");
  checkTailGap(u"بَلَٰٓو\u034Fٔ\u034Fࣱا۟", "alef.isol", "dammatanidgham");

  // The sakt sign keeps its full form when alone. A following pause
  // selects the compact form and attaches to it, even on another word.
  checkTailGap(u"عِوَجَا\u06DC", "alef.fina", "smallhighseen", 40);
  checkTailGap(u"عِوَجَا\u06DC\u06D7", "smallhighseen.stacked", "waqf.qaf", 40);
  const auto sakt = u"مَّرْقَدِنَا\u06DC\u06D7";
  const auto saktLine = shape({sakt, textWidth(sakt), LineJustification::Distribute, LineType::Line},
                              JustStyle::None, none);
  checkInkGap(saktLine, "alef.fina", "smallhighseen.stacked", 40);
  checkInkGap(saktLine, "smallhighseen.stacked", "waqf.qaf", 40);
  for (const auto& glyph : saktLine.glyphs) {
    if (layout.glyphNamePerCode.at(glyph.codepoint) == "waqf.qaf")
      require(glyph.y_offset + layout.getGlyph(glyph)->bbox.ury <= 1550,
              "A pause above the sakt sign must leave headroom for the preceding line");
  }
  checkTailGap(u"حَقࣱّۖ", "dammatanidgham", "waqf.sad", 50);
  checkTailGap(u"كَذَٰلِكَۖ", "fatha", "waqf.sad", 65);

  // Stretch into the expanded tooth and the decomposed heh–meem. The
  // last fatha belongs to beh and the last kasra belongs to heh.
  const auto stretchForMarks = [&](const char16_t* word, const char* expectedBase) {
    const auto result = shape({word, 3100, LineJustification::Distribute, LineType::Line}, JustStyle::None, standard);
    require(std::ranges::any_of(result.glyphs, [&](const auto& glyph) {
      return layout.glyphNamePerCode.at(glyph.codepoint) == expectedBase;
    }), "Clearance test must exercise the stretched base");
    return result;
  };
  checkInkGap(stretchForMarks(u"كَبَٰسِطِ", "behshape.medi.expa"), "fatha", "smallalef.joined", 50);
  const auto heh = stretchForMarks(u"ا\u034Fٔ\u034Fَكْثَرِهِمْ", "heh.init");
  checkInkGap(heh, "reh.fina.afterbehshape", "kasra", 50);
  checkInkGap(heh, "heh.init", "kasra", 50);

  // Page 5 line 11 stretches with contextual kerning and six word spaces.
  const LineToJustify stretchedLine{u"فِي ٱلْا\u034Fٔ\u034Fَرْضِۚ ا\u034Fٔ\u034Fُو۟لَٰٓي\u034Fٔ\u034Fِكَ هُمُ ٱلْخَٰسِرُونَ ۝٢٧ كَيْفَ",
                                    width, LineJustification::Distribute, LineType::Line};
  const auto naturalLineWidth = [&](const digitalkhatt::TextString& text) {
    const LineToJustify input{text, 0, LineJustification::Distribute, LineType::Line};
    return layout.justifyPage(1, width, {input}, false, false, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES,
        {JustType::None, JustStyle::None, ShrinkType::None}, "qpc_v2_layout").front().currentLineWidth;
  };

  // Page 330 line 12. The narrowest body fits below the preferred
  // width. The join to alef stays fixed as more space becomes available.
  const digitalkhatt::TextString kafLine = u"حَصَبُ جَهَنَّمَ ا\u034Fٔ\u034Fَنتُمْ لَهَا وَٰرِدُونَ ۝٩٨ لَوْ كَانَ";
  const auto kafWidth = naturalLineWidth(kafLine);
  const auto kafIndex = kafLine.rfind(u'ك');
  for (const auto shrink : {none, standard}) {
    require(shape(stretchedLine, JustStyle::None, shrink).currentLineWidth == width,
            "Stretch spacing must distribute every remaining font unit regardless of shrink policy");
    for (const auto& [budget, expectedKaf, body] : {
             std::tuple{1000, "kaf.init.beforelam", 0}, std::tuple{1190, "kaf.init.ii", -2},
             std::tuple{1220, "kaf.init.ii", -1}, std::tuple{2100, "kaf.init.ii", 0}}) {
      const auto target = kafWidth + budget;
      const LineToJustify input{kafLine, target, LineJustification::Distribute, LineType::Line};
      const auto result = shape(input, JustStyle::None, shrink);
      require(result.currentLineWidth == target &&
                  std::any_of(result.glyphs.begin(), result.glyphs.end(), [&](const auto& glyph) {
                    return glyph.cluster == kafIndex && layout.glyphNamePerCode.at(glyph.codepoint) == expectedKaf &&
                           glyph.parameters.third == body && glyph.parameters.lefttatweel == 0;
                  }),
              "Kaf body width must follow the available space without stretching the join");
    }
  }

  // Page 186 line 8. The preferred initial kaf exceeds the budget, but
  // its smaller form fits before the medial kaf in word 5 is considered.
  const digitalkhatt::TextString twoKafs = u"وَإ\u034Fِنِ ٱسْتَنصَرُوكُمْ فِي ٱلدِّينِ فَعَلَيْكُمُ ٱلنَّصْرُ إ\u034Fِلَّا عَلَىٰ قَوْمِۭ";
  const auto competing = shape({twoKafs, width, LineJustification::Distribute, LineType::Line}, JustStyle::XScale, standard);
  const auto hasKaf = [&](auto cluster, const char* name, int body) {
    return std::any_of(competing.glyphs.begin(), competing.glyphs.end(), [&](const auto& glyph) {
      return glyph.cluster == cluster && layout.glyphNamePerCode.at(glyph.codepoint) == name && glyph.parameters.third == body;
    });
  };
  require(competing.currentLineWidth == width && hasKaf(twoKafs.find(u'ك'), "kaf.init.ii", -2) &&
              hasKaf(twoKafs.rfind(u'ك'), "kaf.medi.beforemeem", 0),
          "Try the smaller kaf before moving to another word");

  // Allow enough width for one paired extension. The meem-alef join
  // stays compact, so the connection into meem should take the stretch.
  const digitalkhatt::TextString beforeMeem = u"فِيهِمَا";
  const LineToJustify meemLine{beforeMeem, naturalLineWidth(beforeMeem) + 320,
                              LineJustification::Distribute, LineType::Line};
  const auto stretchedMeem = shape(meemLine, JustStyle::None, none);
  require(std::any_of(stretchedMeem.glyphs.begin(), stretchedMeem.glyphs.end(), [&](const auto& glyph) {
    return layout.glyphNamePerCode.at(glyph.codepoint) == "meem.medi" &&
           glyph.parameters.righttatweel == 1 && glyph.parameters.lefttatweel == 0;
  }), "Stretch the join into meem while keeping its exit to alef short");

  const auto stretchWord = [&](const digitalkhatt::TextString& word, int extra) {
    const LineToJustify input{word, naturalLineWidth(word) + extra, LineJustification::Distribute, LineType::Line};
    return shape(input, JustStyle::None, none);
  };
  const auto seenTooth = stretchWord(u"سَبْعَ", 320);
  require(std::any_of(seenTooth.glyphs.begin(), seenTooth.glyphs.end(), [&](const auto& glyph) {
    return layout.glyphNamePerCode.at(glyph.codepoint) == "behshape.medi" &&
           glyph.parameters.righttatweel == 1 && glyph.parameters.lefttatweel == 0;
  }), "Prefer the join from initial seen into the tooth over the join after it");

  for (int extra : {150, 320}) {
    const auto teeth = stretchWord(u"ٱثْنَتَا", extra);
    require(std::any_of(teeth.glyphs.begin(), teeth.glyphs.end(), [&](const auto& glyph) {
      return layout.glyphNamePerCode.at(glyph.codepoint) == "behshape.medi.beforeseen" &&
             glyph.parameters.lefttatweel == 0 && glyph.parameters.righttatweel == (extra == 320 ? 1 : 0);
    }), "Stretch only into the raised tooth when the pair fits");
    require(std::any_of(teeth.glyphs.begin(), teeth.glyphs.end(), [&](const auto& glyph) {
      return layout.glyphNamePerCode.at(glyph.codepoint) == "behshape.medi" && glyph.parameters.righttatweel == 0;
    }), "Keep the next tooth from extending the raised tooth's left join");
  }

  // Three tooth letters can shape without a raised tooth before final noon.
  const auto yubayyin = stretchWord(u"يُبَيِّن", 320);
  require(std::any_of(yubayyin.glyphs.begin(), yubayyin.glyphs.end(), [&](const auto& glyph) {
    return layout.glyphNamePerCode.at(glyph.codepoint) == "behshape.medi.afterlam" &&
           glyph.parameters.lefttatweel == 1;
  }), "Keep the ordinary beh-yeh stretch in yubayyin");
  require(std::any_of(yubayyin.glyphs.begin(), yubayyin.glyphs.end(), [&](const auto& glyph) {
    return layout.glyphNamePerCode.at(glyph.codepoint) == "behshape.medi.beforenoon" &&
           glyph.parameters.righttatweel == 1 && glyph.parameters.lefttatweel == 0;
  }), "Stretch into the yeh and keep its join to final noon compact");

  const auto ibn = stretchWord(u"ٱبْنَ", 650);
  require(std::any_of(ibn.glyphs.begin(), ibn.glyphs.end(), [&](const auto& glyph) {
    return layout.glyphNamePerCode.at(glyph.codepoint) == "behshape.init.beforenoon" && glyph.parameters.lefttatweel == 0;
  }), "Keep initial beh before final noon compact");

  for (int extra : {100, 600, 1100}) {
    const auto lamHah = stretchWord(u"ٱلْحَقُّ", extra);
    const bool open = extra >= 600;
    require(std::any_of(lamHah.glyphs.begin(), lamHah.glyphs.end(), [&](const auto& glyph) {
      return layout.glyphNamePerCode.at(glyph.codepoint) == (open ? "lam.init" : "lam.init.lam_hah") &&
             glyph.parameters.lefttatweel == 0;
    }), "Open lam-hah only when it fits and leave the lam at its natural width");
    require(std::any_of(lamHah.glyphs.begin(), lamHah.glyphs.end(), [&](const auto& glyph) {
      return layout.glyphNamePerCode.at(glyph.codepoint) == (open ? "hah.medi" : "hah.medi.lam_hah") &&
             glyph.parameters.righttatweel == 0;
    }), "Keep the incoming hah join at its natural width");
  }
  const auto lamHahYeh = stretchWord(u"ٱلْحَيِّ", 1100);
  require(std::any_of(lamHahYeh.glyphs.begin(), lamHahYeh.glyphs.end(), [&](const auto& glyph) {
    return layout.glyphNamePerCode.at(glyph.codepoint) == "lam.init.beforehahyeh" && glyph.parameters.lefttatweel == 0;
  }), "Preserve the lam-hah-yeh ligature");

  // Only one join fits. The general pass should start at the end of the line.
  const digitalkhatt::TextString repeated = u"فِيهِ فِيهِ";
  const LineToJustify repeatedLine{repeated, naturalLineWidth(repeated) + 320,
                                  LineJustification::Distribute, LineType::Line};
  const auto distributed = shape(repeatedLine, JustStyle::None, none);
  const auto extended = [](const auto& glyph) { return glyph.parameters.lefttatweel > 0; };
  require(std::count_if(distributed.glyphs.begin(), distributed.glyphs.end(), extended) == 1 &&
              std::find_if(distributed.glyphs.begin(), distributed.glyphs.end(), extended)->cluster == repeated.rfind(u'ي'),
          "Give the last word the available stretch when competing joins are equivalent");

  const digitalkhatt::TextString finalNoon = u"مِنْ";
  const LineToJustify noonLine{finalNoon, naturalLineWidth(finalNoon) + 650,
                              LineJustification::Distribute, LineType::Line};
  const auto stretchedNoon = shape(noonLine, JustStyle::None, none);
  require(std::any_of(stretchedNoon.glyphs.begin(), stretchedNoon.glyphs.end(), [&](const auto& glyph) {
    return layout.glyphNamePerCode.at(glyph.codepoint) == "noon.fina.expa" &&
           glyph.parameters.righttatweel == 0 && glyph.parameters.lefttatweel > 0;
  }), "Expand the final noon body without lengthening the incoming join");

  // Page 268 line 11. The yeh of the following word selects fehshape.init.beforeyeh.
  const digitalkhatt::TextString beforeFeh = u"يَعْقِلُونَ ۝١٢ وَمَا ذَرَا\u034Fٔ\u034Fَ لَكُمْ فِي ٱلْا\u034Fٔ\u034Fَرْضِ مُخْتَلِفًا";
  const auto medialKaf = beforeFeh.find(u'ك');
  // Exercise the contextual width threshold and the full positive body range.
  const auto baseWidth = naturalLineWidth(beforeFeh);
  for (const auto& [budget, expectedKaf, body] : {
           std::tuple{1000, "kaf.medi.beforemeem", 0}, std::tuple{1220, "kaf.medi.ii", -2},
           std::tuple{1250, "kaf.medi.ii", -1},
           std::tuple{1820, "kaf.medi.ii", 0}, std::tuple{2750, "kaf.medi.ii", 1},
           std::tuple{3750, "kaf.medi.ii", 2}, std::tuple{3860, "kaf.medi.ii", 2}}) {
    const auto target = baseWidth + budget;
    const LineToJustify input{beforeFeh, target, LineJustification::Distribute, LineType::Line};
    const auto result = layout.justifyPage(1, target, {input}, false, false, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES,
        {JustType::DeclPolicy, JustStyle::None, ShrinkType::None, -1, none}, "qpc_v2_layout").front();
    require(result.currentLineWidth == target && std::any_of(result.glyphs.begin(), result.glyphs.end(), [&](const auto& glyph) {
      return glyph.cluster == medialKaf && layout.glyphNamePerCode.at(glyph.codepoint) == expectedKaf &&
             glyph.parameters.third == body;
    }), "The stretch threshold must include the contextual form of the next word's first base on any layout");
  }

  // Check hamza-below kerning at the natural width of page 439 line 11
  // and the stretched width of page 232 line 8.
  const auto* hamzaLine = u"وَلَا يَحِيقُ ٱلْمَكْرُ ٱلسَّيِّي\u034Fٔ\u034Fُ إ\u034Fِلَّا بِا\u034Fٔ\u034Fَهْلِهِۦۚ فَهَلْ يَنظُرُونَ إ\u034Fِلَّا سُنَّتَ";
  for (const auto& [text, target] : {
           std::pair{hamzaLine, naturalLineWidth(hamzaLine)},
           std::pair{u"مُحِيطࣱ ۝٩٢ وَيَٰقَوْمِ ٱعْمَلُوا۟ عَلَىٰ مَكَانَتِكُمْ إ\u034Fِنِّي عَٰمِلࣱۖ", width}}) {
    const LineToJustify lineWithKerning{text, target, LineJustification::Distribute, LineType::Line};
    const auto result = layout.justifyPage(1, target, {lineWithKerning}, false, false,
        HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES,
        {JustType::DeclPolicy, JustStyle::None, ShrinkType::None, -1, standard}, "qpc_v4_layout").front();
    require(std::abs(result.currentLineWidth - target) <= 1,
            "Standard fitting must include contextual kerning");
  }

  const auto word = line.text.find(u"كَذَٰلِكَ");
  std::array<geometry::GeometrySet, 2> parts;
  int pen = 0;
  for (const auto& glyph : compact.glyphs) {
    pen -= glyph.x_advance;
    if (glyph.cluster != word && glyph.cluster != word + 2) continue;
    const auto* instance = layout.getGlyph(glyph);
    const auto& name = instance->sourceGlyphCode ? layout.glyphNamePerCode.at(*instance->sourceGlyphCode) : instance->name;
    const int part = name == "kaf.init" ? 0 : name == "dal.fina" ? 1 : -1;
    if (part >= 0)
      parts[part] = geometry::buildConvexPartsFromCubics(geometry::getGlyphCubic(instance->mpPath()), .1)
                        .translated(pen + glyph.x_offset, glyph.y_offset);
  }
  require(!parts[0].empty() && !parts[1].empty(), "Missing kāf or dhāl in kadhalika");
  require(geometry::getDistance(parts[0], parts[1], 1000).contact.intersect, "The kāf and dhāl must remain joined");
  const auto shoulders = geometry::getDistance(inkAbove(parts[0], 100), inkAbove(parts[1], 100), 1000).contact;
  require(!shoulders.intersect && shoulders.depth_or_gap >= 70,
          "The kāf and dhāl must retain their clearance above the join");
}

static void checkDefaultAttachments(OtLayout& layout, double nuqta) {
  auto row = [&](const char* lookupName, const char* rowName) -> MarkBaseSubtable& {
    const auto* lookup = layout.lookups.at(layout.lookupsIndexByName.at(lookupName));
    require(lookup->type == Lookup::mark2base || lookup->type == Lookup::mark2mark,
        "Expected a mark attachment lookup");
    for (auto* subtable : lookup->subtables)
      if (subtable->name == rowName) return static_cast<MarkBaseSubtable&>(*subtable);
    throw std::runtime_error(std::string("Missing attachment row ") + rowName);
  };
  auto& dots = row("defaultdotmarks", "onedotup");
  const auto allDots = layout.classtoUnicode("dotmarks");
  const auto upperDots = layout.classtoUnicode("topdotmarks");
  const auto lowerDots = layout.classtoUnicode("downdotmarks");
  const auto marks = layout.classtoUnicode("marks");
  for (const std::string name : {"onedotup", "twodotsup", "three_dots", "onedotdown", "twodotsdown"}) {
    const auto code = layout.glyphCodePerName.at(name);
    const bool below = name.ends_with("down");
    const auto& group = row("defaultdotmarks", name.c_str()).classes.at(name);
    require(group.mark.size() == 1 && group.mark.contains(name) &&
                marks.contains(code) && allDots.contains(code) &&
                upperDots.contains(code) == !below && lowerDots.contains(code) == below,
            "Each dot needs its own attachment and the corresponding mark filters");
  }
  auto& jeem = row("jeem.stack", "subtable1");
  const auto& jeemRange = layout.expandableGlyphs.at("hah.fina");
  for (const auto* group : {"onedotdown", "kasra", "kasratan", "kasratanidgham"}) {
    const auto neutral = jeem.getBaseAnchor("hah.fina", group, {});
    for (double right : {jeemRange.minRight, jeemRange.minRight / 2, jeemRange.maxRight / 2, jeemRange.maxRight})
      require(jeem.getBaseAnchor("hah.fina", group, {.righttatweel = right}) == neutral,
              "The final jeem dot and vowel must stay on the bowl when its right join changes");
  }
  auto& upper = row("defaultmarkposition", "topmarks");
  auto& lower = row("defaultmarkposition", "lowmarks");
  const auto& vowels = upper.classes.at("topmarks").mark;
  require(vowels.contains("fatha") && vowels.contains("sukun") && !vowels.contains("shadda") &&
              !vowels.contains("smallalef") && !lower.classes.at("lowmarks").mark.contains("hamzabelow"),
      "Base-specific rows allow general fallback, specialized marks bypass it");

  auto checkPoint = [&](MarkBaseSubtable& table, const char* group, const char* name,
                        const char* point, GlyphParameters params) {
    const auto* glyph = layout.getGlyph(name, params);
    const auto intrinsic = glyph->anchors.at({point, GlyphVis::AnchorType::MarkAnchor}).anchor;
    auto& offsets = table.classes.at(group).baseparameters;
    const auto saved = offsets;
    offsets[name] = Point(17, -23);
    require(table.getBaseAnchor(name, group, params) == intrinsic + Point(17, -23),
        "A saved adjustment must be applied once to the current glyph's own point");
    offsets = saved;
  };
  auto& damma = row("defaultmarkposition", "vowelabove.damma");
  require(damma.classes.at("vowelabove.damma").mark.size() == 1 &&
              damma.classes.at("vowelabove.damma").mark.contains("damma") && vowels.contains("damma"),
          "An individual vowel anchor must keep the fallback class intact");
  checkPoint(damma, "vowelabove.damma", "kaf.init.beforemeem", "vowelabove.damma", {});
  auto& hamza = row("defaultmarkposition", "vowelbelow.hamzabelow");
  for (const auto* lookup : {"rehwaw.hamza", "rehwaw.hamzaAfterAlef"}) {
    auto& seat = row(lookup, "subtable1");
    const auto& range = layout.expandableGlyphs.at("behshape.init");
    const auto neutral = seat.getBaseAnchor("behshape.init", "hamzabelow", {});
    for (double left : {range.minLeft, range.minLeft / 2, range.maxLeft / 2, range.maxLeft}) {
      const auto point = seat.getBaseAnchor("behshape.init", "hamzabelow", {.lefttatweel = left});
      require(std::abs(point.x() - neutral.x() - left * nuqta) <= 1 && point.y() == neutral.y(),
              "The contextual hamza must follow the tooth throughout its width range");
    }
  }
  checkPoint(hamza, "vowelbelow.hamzabelow", "waw.fina", "vowelbelow.hamzabelow", {});
  for (const auto* base : {"behshape.init", "behshape.init.beforenoon"}) {
    const auto& range = layout.expandableGlyphs.at(base);
    const auto origin = hamza.getBaseAnchor(base, "vowelbelow.hamzabelow", {});
    for (double left : {range.minLeft, range.minLeft / 2, 0.0, range.maxLeft / 2, range.maxLeft}) {
      GlyphParameters params{.lefttatweel = left};
      checkPoint(hamza, "vowelbelow.hamzabelow", base, "vowelbelow.hamzabelow", params);
      const auto anchor = hamza.getBaseAnchor(base, "vowelbelow.hamzabelow", params);
      require(std::abs(anchor.x() - origin.x() - left * nuqta) <= 1 && anchor.y() == origin.y(),
          "Hamza below must follow the tooth when the left join changes width");
    }
  }
  const auto neutral = dots.getBaseAnchor("feh.isol", "onedotup", {});
  const digitalkhatt::layout::AnchorTarget target{"defaultdotmarks", "onedotup", "feh.isol"};
  const auto description = digitalkhatt::layout::describeAnchor(layout, target, {});
  require(description.source == "Glyph anchor group" && description.resolved == neutral,
      "The inspector must recognize the glyph anchor and report the actual position");
  const Point movement{13, -9};
  require(digitalkhatt::layout::adjustmentForMove(layout, target, {.lefttatweel = 2}, movement) ==
              description.adjustment + movement && dots.getBaseAnchor("feh.isol", "onedotup", {}) == neutral,
      "A drag on a stretched base must yield the requested offset without changing the saved position");
  {
    auto* feh = layout.getGlyph("feh.isol", {});
    const auto saved = feh->anchors;
    const auto type = GlyphVis::AnchorType::MarkAnchor;
    feh->anchors.at({"dotabove", type}).anchor = Point{};
    require(dots.getBaseAnchor("feh.isol", "onedotup", {}) == description.adjustment,
        "The binding must read an edited point at the origin");
    feh->anchors[{"defaultdotmarks_onedotup", type}] = {Point{35, 60}, int(type)};
    require(dots.getBaseAnchor("feh.isol", "onedotup", {}) == description.adjustment + Point{35, 60},
        "A lookup-specific override must take precedence over an intrinsic point");
    feh->anchors = saved;
  }
  const auto& limits = layout.expandableGlyphs.at("feh.isol");
  for (double left : {limits.minLeft, limits.minLeft / 2, 0.0, limits.maxLeft / 2, limits.maxLeft}) {
    GlyphParameters params{.lefttatweel = left};
    checkPoint(dots, "onedotup", "feh.isol", "dotabove", params);
    const auto dot = dots.getBaseAnchor("feh.isol", "onedotup", params);
    require(std::abs(dot.x() - neutral.x() - nuqta * left) <= 1 && dot.y() == neutral.y(),
        "The isolated feh dot must travel with the head throughout the width range");
  }
  checkPoint(row("defaultdotmarks", "twodotsup"), "twodotsup", "qaf.isol", "dotabove", {.lefttatweel = -0.75});
  checkPoint(lower, "lowmarks", "meem.fina.basmala", "vowelbelow", {.righttatweel = 1});
  checkPoint(upper, "topmarks", "seen.fina.expa", "vowelabove", {.lefttatweel = 1});

  auto checkSmallLetter = [&](const char* rowName, const char* group, const char* name,
                              const char* lookup = "defaultmarkposition") {
    auto& marks = row(lookup, rowName);
    auto& offsets = marks.classes.at(group).baseparameters;
    const auto saved = offsets;
    const auto& range = layout.expandableGlyphs.at(name);
    const auto* source = layout.getGlyph(name, {});
    offsets[name] = movement;
    for (double left : {range.minLeft, range.minLeft / 2, 0.0, 0.01, range.maxLeft / 2, range.maxLeft}) {
      for (double right : {range.minRight, 0.0, range.maxRight}) {
        GlyphParameters params{.lefttatweel = left, .righttatweel = right};
        const auto* instance = layout.getGlyph(name, params);
        Point expected{0, 250};
        if (std::string_view(group) == "roundedfilledhigh")
          expected += Point(0, int(std::round(left * nuqta)));
        else if (instance->leftAnchor)
          expected += Point(std::string_view(lookup) == "defaultmarkposition" ? 0 :
                                (instance->matrix.xpart - source->matrix.xpart) / 2,
                            instance->matrix.ypart - source->matrix.ypart);
        const auto anchor = marks.getBaseAnchor(name, group, params);
        require(anchor.x() == expected.x() + movement.x() &&
                    std::abs(anchor.y() - expected.y() - movement.y()) <= 1,
            "Small letters must follow the drawing and apply a drag exactly once at every width");
      }
    }
    GlyphParameters params{.lefttatweel = range.maxLeft / 2};
    const auto expected = marks.getBaseAnchor(name, group, params);
    const auto* variant = layout.getAlternate(source->charcode, params, true);
    require(variant->name != name && marks.getBaseAnchor(variant->name, group, {}) == expected,
        "Named width variants must inherit the same adjustment as live instances");
    offsets[variant->name] = Point(3, 4);
    require(marks.getBaseAnchor(variant->name, group, {}) == expected + Point(3, 4),
        "An additional variant adjustment must apply once alongside the inherited adjustment");
    offsets = saved;
  };
  checkSmallLetter("smallletters", "smallletters", "ain.init");
  checkSmallLetter("smallletters", "smallletters", "alef.isol");
  checkSmallLetter("joinedmarks", "hamzaabove", "behshape.medi");
  checkSmallLetter("smallhighyeh", "smallhighyeh", "behshape.medi");
  checkSmallLetter("roundedfilledhigh", "roundedfilledhigh", "alef.isol");
  checkSmallLetter("smallhighnoon", "smallhighnoon", "behshape.init");
  checkSmallLetter("smallletters", "smallletters", "seen.medi.basmala");
  checkSmallLetter("subtable1", "beforeheh", "ain.init", "joinedsmallletters.l2");
  checkSmallLetter("subtable1", "beforewaw", "meem.medi", "joinedsmallletters.l3");
  checkSmallLetter("subtable1", "beforesad", "behshape.init", "joinedsmallletters.l4");
  checkSmallLetter("subtable1", "beforetah", "behshape.medi", "joinedsmallletters.l5");
  checkSmallLetter("subtable1", "beforeSadMaddah", "hah.medi.afterbeh", "joinedsmallletters.alefMaddah");
  checkSmallLetter("subtable1", "afterWawMaddah", "seen.medi", "joinedsmallletters.wawMaddah");
  auto checkJoinedPair = [&](const char* lookup, const char* base) {
    checkSmallLetter("subtable1", "joinedPair", base, lookup);
    auto& pair = row(lookup, "subtable1");
    const auto& members = pair.classes.at("joinedPair").markCodes;
    require(members.contains(layout.glyphCodePerName.at("smallalef.joined")) &&
                members.contains(layout.glyphCodePerName.at("hamzaabove.joined")),
            "The small alef and hamza must use the same adjustable base anchor");
    const auto alef = pair.getMarkAnchor("smallalef.joined", "joinedPair", {});
    const auto hamza = pair.getMarkAnchor("hamzaabove.joined", "joinedPair", {});
    require(alef.x() < hamza.x() && alef.y() < hamza.y(),
            "The small alef must sit to the right of and above the joined hamza");
  };
  checkJoinedPair("joinedsmallletters.pairBeforeAlef", "behshape.init");
  checkJoinedPair("joinedsmallletters.pairBeforeWaw", "seen.init");
  checkPoint(row("defaultmarkposition", "smallletters"), "smallletters", "ain.init",
             "smallletter", {.lefttatweel = 2});
  checkPoint(row("joinedsmallletters.l2", "subtable1"), "beforeheh", "ain.init",
             "joinmidpoint", {.lefttatweel = 2});
  checkPoint(row("defaultmarkposition", "joinedmarks"), "hamzaabove", "fehshape.init",
             "smallletter.hamzaabove", {.lefttatweel = 5});
  checkPoint(row("defaultmarkposition", "roundedfilledhigh"), "roundedfilledhigh", "alef.isol",
             "smallletter.roundedfilledhigh", {.lefttatweel = -1.5});

  // The class-specific point can be edited without affecting sibling rows.
  auto& base = layout.glyphs.at("behshape.medi");
  const auto points = base.anchors;
  const auto markType = GlyphVis::AnchorType::MarkAnchor;
  auto& joined = row("defaultmarkposition", "joinedmarks");
  auto& letters = row("defaultmarkposition", "smallletters");
  {
    auto& stack = row("joinedsmallletters.maddah", "subtable1");
    auto& offsets = letters.classes.at("smallletters").baseparameters;
    const auto saved = offsets;
    offsets[base.name] = movement;
    for (double left : {-0.5, 2.0, 5.0}) {
      GlyphParameters params{.lefttatweel = left};
      const auto point = letters.getBaseAnchor(base.name, "smallletters", params);
      require(stack.getBaseAnchor(base.name, "smallletters", params) == point,
              "A different mark origin must still follow the edited small-letter base");
      require(letters.getMarkAnchor("smallalef.joined", "smallletters", {}) -
                  stack.getMarkAnchor("smallalef.joined", "smallletters", {}) == Point(62, 0),
              "The extra maddah reservation must stay constant across widths");
    }
    offsets = saved;
  }
  const auto original = letters.getBaseAnchor(base.name, "smallletters", {});
  base.anchors[{"smallletter.hamzaabove", markType}] = {Point{35, 60}, int(markType)};
  checkPoint(joined, "hamzaabove", base.name.c_str(), "smallletter.hamzaabove", {});
  require(letters.getBaseAnchor(base.name, "smallletters", {}) == original,
      "A point for the joined hamza must not move the other small letters");
  base.anchors = points;

  auto& iqlab = row("defaultmkmk", "defaultmkmkmeemiqlab");
  const auto leftEnd = iqlab.getBaseAnchor("fatha", "meemiqlab", {});
  const auto& fatha = layout.expandableGlyphs.at("fatha");
  auto& pauseOnStroke = row("waqf.stackLeft", "subtable1");
  const GlyphVis::AnchorKey strokeCentre{"markorigin", GlyphVis::AnchorType::Anchor};
  const auto inset = pauseOnStroke.getBaseAnchor("fatha", "pauseAnchor", {}).x() -
      layout.getGlyph("fatha", {})->anchors.at(strokeCentre).anchor.x();
  const double strokeWidth = layout.getGlyph("fatha", {})->width;
  for (double left : {fatha.minLeft, fatha.minLeft / 2, 0.0, 0.375, 0.625, 1.0, fatha.maxLeft / 2, fatha.maxLeft}) {
    GlyphParameters params{.lefttatweel = left};
    const auto* stroke = layout.getGlyph("fatha", params);
    const double growth = stroke->width - strokeWidth;
    require(std::abs(growth - left * nuqta) <= 1,
        "Fatha must grow by one nuqta per width unit");
    require(iqlab.getBaseAnchor("fatha", "meemiqlab", params) == leftEnd,
        "The iqlab meem must stay at the left end as the fatha changes length to the right");
    checkPoint(pauseOnStroke, "pauseAnchor", "fatha", "waqf.stackLeft_pauseAnchor", params);
    const auto current = pauseOnStroke.getBaseAnchor("fatha", "pauseAnchor", params);
    const auto centre = stroke->anchors.at(strokeCentre).anchor.x();
    // Both anchors are quantized separately, sometimes on opposite sides of zero.
    require(std::abs(centre - stroke->width / 2) <= 1 && std::abs(current.x() - centre - inset) <= 1,
        "The pause on a fatha must follow the middle of the stroke");
  }

  auto& originPause = row("waqf.base", "subtable1");
  checkPoint(originPause, "pauseCompact", "meem.fina.afterkaf", "waqf.base", {});
  checkPoint(originPause, "pauseQafSign", "meem.fina.afterkaf", "waqf.base_pauseQafSign", {});
  checkPoint(originPause, "pauseWide", "meem.fina.afterkaf", "waqf.base_pauseWide", {});
  checkPoint(originPause, "pauseQafSign", "alef.fina.lamalef", "waqf.base", {});
  checkPoint(originPause, "pauseWide", "alef.fina.lamalef", "waqf.base_pauseWide", {});
  for (const auto* group : {"pauseCompact", "pauseQafSign", "pauseWide"})
    checkPoint(originPause, group, "hamza.isol", "waqf.base", {});

  auto& pause = row("waqf.base", "subtable2");
  auto& stack = row("waqf.stack", "subtable1");
  const auto signs = layout.classtoUnicode("waqfmarks");
  require(!signs.empty(), "Missing pause signs");
  for (const auto code : signs) {
    const auto& name = layout.glyphNamePerCode.at(code);
    const auto* glyph = layout.getGlyph(name, {});
    const auto point = glyph->anchors.at({"pauseAnchor_mark", markType}).anchor;
    require(std::count_if(originPause.classes.begin(), originPause.classes.end(),
                [code](const auto& entry) { return entry.second.markCodes.contains(code); }) == 1,
        "Each pause sign must belong to exactly one group on the special endings");
    for (auto* table : {&pause, &stack, &pauseOnStroke}) {
      require(table->classes.at("pauseAnchor").markCodes.contains(code),
          "All pause signs must be available on the base and both kinds of mark stack");
      require(table->getMarkAnchor(name, "pauseAnchor", {}) == point,
          "A pause sign must present the same optical point to a base and a mark");
    }
  }
  const auto& stem = layout.expandableGlyphs.at("alef.isol");
  const auto tip = pause.getBaseAnchor("alef.isol", "pauseAnchor", {});
  for (double left : {stem.minLeft, stem.minLeft / 2, 0.0, stem.maxLeft / 2, stem.maxLeft}) {
    GlyphParameters params{.lefttatweel = left};
    checkPoint(pause, "pauseAnchor", "alef.isol", "pauseAnchor", params);
    const auto current = pause.getBaseAnchor("alef.isol", "pauseAnchor", params);
    require(current.x() == tip.x() && std::abs(current.y() - tip.y() - left * nuqta) <= 1,
        "The pause on alef must follow its tip");
  }
  const auto& join = layout.expandableGlyphs.at("behshape.fina");
  const auto edge = pause.getBaseAnchor("behshape.fina", "pauseAnchor", {});
  for (double right : {join.minRight, join.minRight / 2, join.maxRight / 2, join.maxRight})
    require(pause.getBaseAnchor("behshape.fina", "pauseAnchor", {.righttatweel = right}) == edge,
        "Lengthening the join must keep the pause over the left edge of the bowl");

  for (double left : {join.minLeft, join.minLeft / 2, join.maxLeft / 2, join.maxLeft}) {
    for (double right : {join.minRight, 0.0, join.maxRight}) {
      const GlyphParameters size{.lefttatweel = left, .righttatweel = right};
      const auto actual = pause.getBaseAnchor("behshape.fina", "pauseAnchor", size);
      // The stored anchor and translation are quantized to whole font units.
      require(std::abs(actual.x() - edge.x()) <= 1 && actual.y() == edge.y(),
          "The pause must remain over the left edge as the body and join vary independently");
    }
  }

  // Contextual rows can use the same class name without opting into the point.
  const auto* contextual = layout.lookups.at(layout.lookupsIndexByName.at("adjusttopmarks.meemiqlab.1"));
  require(contextual->type == Lookup::mark2base, "Expected a contextual mark-to-base lookup");
  auto& table = static_cast<MarkBaseSubtable&>(*contextual->subtables.at(0));
  const auto* seen = layout.getGlyph("seen.fina.expa", {});
  require(!layout.getAnchor(*seen, table, "topmarks", {}) &&
              !seen->conatinsAnchor("topmarks", GlyphVis::AnchorType::MarkAnchor),
      "The default vowel point must not replace the contextual meemiqlab anchor");

  auto& shadda = row("defaultmarkposition", "shadda");
  for (const std::string name : {"noon.isol.expa", "behshape.fina.expa"}) {
    const auto* source = layout.getGlyph(name, {});
    const auto& range = layout.expandableGlyphs.at(name);
    for (auto* marks : {&upper, &shadda}) {
      const auto& group = marks->name;
      const auto neutral = marks->getBaseAnchor(name, group, {});
      const auto& offsets = marks->classes.at(group).baseparameters;
      const auto savedOffset = offsets.find(name);
      const int dx = savedOffset == offsets.end() ? 0 : savedOffset->second.x();
      require(neutral.x() == int(source->width * 0.4) + dx, "Preserve the neutral bowl position");
      for (double left : {0.0, 0.01, range.maxLeft / 2, range.maxLeft}) {
        for (double right : {range.minRight, 0.0, range.maxRight / 2, range.maxRight}) {
          GlyphParameters params{.lefttatweel = left, .righttatweel = right};
          const auto* instance = layout.getGlyph(name, params);
          const auto anchor = marks->getBaseAnchor(name, group, params);
          const auto center = instance->anchors.at({"bowlcenter", GlyphVis::AnchorType::Anchor}).anchor;
          require(anchor.x() - center.x() == neutral.x() - int(source->width * 0.5) &&
                      std::abs(anchor.x() - neutral.x() - (instance->width - source->width) / 2) <= 1,
              "A width change must move the upper anchor with the bowl without a jump at neutral");
        }
      }
    }
  }

  // A new landmark on a previously unclassified drawing needs no name rule.
  auto& drawing = layout.glyphs.at("behshape.init");
  const auto saved = drawing.anchors;
  const auto type = GlyphVis::AnchorType::Anchor;
  drawing.anchors[{"marktop", type}] = {Point{210, 600}, int(type)};
  const auto first = shadda.getBaseAnchor(drawing.name, "shadda", {});
  drawing.anchors.at({"marktop", type}).anchor += Point{24, -17};
  require(shadda.getBaseAnchor(drawing.name, "shadda", {}) == first + Point{24, -17},
      "A mark must follow a moved crown on both axes");
  drawing.anchors = saved;
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  constexpr double narrowQafDelta = -99.8474304;
  constexpr double wideQafDelta = 86.0792626;
  const auto project = fs::absolute(argv[1]);
  const auto temporary = fs::temp_directory_path() /
      ("madina-profiles-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directory(temporary);
  try {
    const auto features = temporary / "profiles.fea";
    std::ofstream(features) << R"(
if isJustificationProfile {
  lookup profile.test.justification { feature test; pos space <0 0 1 0>; } profile.test.justification;
}
if isPortableProfile {
  lookup profile.test.portable { feature test; pos space <0 0 2 0>; } profile.test.portable;
}
feature test {
  if isJustificationProfile {
    lookup profile.test.justification;
  }
  if isPortableProfile {
    lookup profile.test.portable;
  }
} test;
)";
    for (bool extended : {false, true}) {
      for (const std::string selected : {"", "justification", "live", "portable", "legacy"}) {
        MPFont font;
        initialize(font, project);
        if (selected == "legacy") font.execute("string fontProfile;");
        else if (!selected.empty()) font.execute("fontProfile := \"" + selected + "\";");
        OtLayout layout(&font, extended, false);
        const bool portable = selected == "portable";
        require(font.boolVariable("isPortableProfile") == portable &&
                    font.boolVariable("isJustificationProfile") == !portable,
            "Feature conditionals must observe the selected profile");
        require(!font.boolVariable("isForCoreText"),
            "Profile selection must preserve isForCoreText");
        layout.loadLookupFile(features.string());
        require(layout.lookupsIndexByName.contains("profile.test.portable") == portable &&
                    layout.lookupsIndexByName.contains("profile.test.justification") == !portable,
            "Only the selected profile's conditional lookup must be included");
      }
    }
    {
      MPFont font;
      initialize(font, project);
      OtLayout liveLayout(&font, false, true);
      require(liveLayout.isOTVar, "Justification may export the SCLX axis");
      liveLayout.loadLookupFile("features.fea");
      checkMarkScheduling(liveLayout);
      const double neutralQafWidth = liveLayout.getGlyph("qaf.isol", {})->width;
      const double nuqta = font.internalNumericVariable("nuqta");
      checkDefaultAttachments(liveLayout, nuqta);
      liveLayout.loadLookupFile("features.fea");
      checkMarkScheduling(liveLayout);
      checkDefaultAttachments(liveLayout, nuqta);
      // The earlier isolated designs retain their continuous width axes.
      for (const auto* name : {"behshape.isol", "dal.isol", "feh.isol", "hamza.isol",
                               "heh.isol", "kaf.isol", "reh.isol"}) {
        const auto& limits = liveLayout.expandableGlyphs.at(name);
        const double neutral = liveLayout.getGlyph(name, {})->width;
        require(limits.minLeft < 0 && limits.maxLeft > 0, "Missing isolated width range");
        for (double left : {limits.minLeft, limits.minLeft / 2, limits.maxLeft / 2, limits.maxLeft})
          require(std::abs(liveLayout.getGlyph(name, {.lefttatweel = left})->width - neutral - left * nuqta) < 0.001,
              "Continuous isolated widths must vary by one nuqta per unit");
      }

      // The body displacement is snapped to whole units before drawing.
      for (const auto* name : {
            "ain.fina", "ain.isol", "alefmaksura.isol", "behshape.fina", "dal.fina",
            "dal.fina.afterlam", "feh.fina", "hah.fina", "hah.isol", "heh.fina", "heh.fina.afterlam",
            "kaf.fina", "kaf.fina.afterlam", "lam.fina", "lam.fina.afterkaf", "lam.isol", "meem.fina",
            "meem.fina.afterheh", "meem.fina.afterkaf", "noon.fina.afterbeh", "qaf.fina", "reh.fina",
            "reh.fina.afterbehshape", "reh.fina.afterseen", "sad.fina", "sad.isol", "seen.fina",
            "seen.isol", "tah.fina", "tah.isol", "waw.fina", "yehshape.fina", "yehshape.fina.afterbeh",
            "yehshape.fina.ii", "yehshape.isol"}) {
        const auto& limits = liveLayout.expandableGlyphs.at(name);
        require(limits.minLeft < 0 && limits.maxLeft > 0,
            "Body masters must support both shrinking and stretching");
        const double neutral = liveLayout.getGlyph(name, {})->width;
        const auto checkBody = [&](double right) {
          const auto* base = liveLayout.getGlyph(name, {.righttatweel = right});
          require(std::abs(base->width - neutral - right * nuqta) <= 1,
              "The incoming join must vary by one nuqta per unit within whole-unit rounding");
          for (double left : {limits.minLeft, limits.minLeft / 2, 0.0, limits.maxLeft / 2, limits.maxLeft}) {
            const auto* glyph = liveLayout.getGlyph(name, {.lefttatweel = left, .righttatweel = right});
            const double delta = glyph->width - base->width;
            require(std::abs(delta - left * nuqta) <= 0.5001 && std::abs(delta - std::round(delta)) < 0.001,
                "Body displacement must be the nearest whole font unit at every join length");
            if (base->rightAnchor) {
              checkEntryJoin(*glyph);
              require(glyph->rightAnchor && *glyph->rightAnchor == *base->rightAnchor,
                  "Changing body width must preserve the incoming join in drawing coordinates");
            }
          }
        };
        checkBody(0);
        for (double limit : {limits.minRight, limits.maxRight}) {
          if (limit == 0) continue;
          checkBody(limit / 2);
          checkBody(limit);
        }
      }
      for (const auto* name : {"sad.fina.expa", "seen.fina.expa", "yehshape.fina.expa"})
        for (double left : {0.0, 0.5, 1.0, 10.0, 20.0})
          checkEntryJoin(*liveLayout.getGlyph(name, {.lefttatweel = left}));
      const auto& qafLimits = liveLayout.expandableGlyphs.at("qaf.isol");
      for (double left : {qafLimits.minLeft - 1, qafLimits.minLeft, narrowQafDelta / nuqta, -0.5,
                          0.5, wideQafDelta / nuqta, qafLimits.maxLeft, qafLimits.maxLeft + 1}) {
        const double expectedDelta = std::clamp(left, qafLimits.minLeft, qafLimits.maxLeft) * nuqta;
        const double width = liveLayout.getGlyph("qaf.isol", {.lefttatweel = left})->width;
        require(std::abs(width - neutralQafWidth - expectedDelta) < 0.001,
            "Regular isolated qaf must vary by one nuqta per unit within its permitted range");
      }
      const double scaledQafWidth = liveLayout.getGlyph("qaf.isol", {.lefttatweel = 0.5, .scalex = 125})->width;
      const double qafWidth = liveLayout.getGlyph("qaf.isol", {.lefttatweel = 0.5})->width;
      require(std::abs(scaledQafWidth - 1.25 * qafWidth) < 0.001,
          "The qaf width axis must compose with the font's horizontal scale");
      require(liveLayout.lookupsIndexByName.contains("cv01") &&
                  liveLayout.lookupsIndexByName.contains("cv18"),
          "Justification must generate the production character variants");
      {
        const ScopedFontProfile profileOverride(font, FontProfile::Portable);
        OtLayout exportLayout(&font, false, true);
        require(!exportLayout.isOTVar, "Portable export must omit the justification-only SCLX axis");
        exportLayout.loadLookupFile("features.fea");
        checkMarkScheduling(exportLayout);
        require(font.boolVariable("isPortableProfile") &&
                    !exportLayout.lookupsIndexByName.contains("cv01") &&
                    !exportLayout.lookupsIndexByName.contains("cv18"),
            "Portable must skip the production character variant generator");
        require(liveLayout.lookupsIndexByName.contains("othercalt.l2") &&
                    !exportLayout.lookupsIndexByName.contains("othercalt.l2"),
            "Portable must skip othercalt.l2");
        for (const auto* name : {"shrink.joins", "shrink.bodies"})
          require(liveLayout.lookupsIndexByName.contains(name) && !exportLayout.lookupsIndexByName.contains(name),
              "Natural shrinking belongs to the justification profile");
        for (const auto* name : {"MadinaShrinkBodies", "MadinaOpenDisconnected", "MadinaShrinkWordSpace", "MadinaShrinkLetterSpace"})
          require(!liveLayout.lookupsIndexByName.contains(name) && !exportLayout.lookupsIndexByName.contains(name),
              "The generated shrink lookups belong to the offline experiment");
      }
      require(font.stringVariable("fontProfile") == "justification" &&
                  font.boolVariable("isJustificationProfile") && !font.boolVariable("isPortableProfile"),
          "OpenType export must restore the live editor profile");
    }
    {
      MPFont font;
      auto sources = read(project.parent_path() / "glyphs.mp");
      // Extrapolate a direct drawing and a composite without moving their masters.
      for (const auto* name : {"behshape.fina", "sad.fina"}) {
        const auto start = sources.find(std::string("defchar(") + name + ",");
        const auto end = sources.find(';', sources.find("bodyWidths(", start));
        require(end < sources.find("enddefchar;", start), "Missing body width declaration");
        sources.insert(end + 1, "\nbodyRange(-1,1);");
      }
      const std::regex setting(R"(^[ \t]*qafIsolLeftRange\s*:=[^;]+;)", std::regex_constants::multiline);
      require(std::regex_search(sources, setting), "Missing permitted range in the isolated qaf glyph");
      initialize(font, project, std::regex_replace(sources, setting, "qafIsolLeftRange := (-1,1);"));
      OtLayout layout(&font, false, true);
      const double nuqta = font.internalNumericVariable("nuqta");
      for (const auto* name : {"behshape.fina", "sad.fina"}) {
        const double neutral = layout.getGlyph(name, {})->width;
        for (double left : {-1.25, -1.0, -0.75, 0.75, 1.0, 1.25}) {
          const auto* glyph = layout.getGlyph(name, {.lefttatweel = left});
          const auto delta = std::round(std::clamp(left, -1.0, 1.0) * nuqta);
          require(glyph->width == neutral + delta, "Body extrapolation must stop at the declared range");
          checkEntryJoin(*glyph);
        }
      }
      const auto& limits = layout.expandableGlyphs.at("qaf.isol");
      require(limits.minLeft == -1 && limits.maxLeft == 1, "The live layout must use the range from the qaf glyph");
      const double neutralFloor = layout.getGlyph("qaf.isol", {})->bbox.lly;
      for (const auto [reference, limit] : {std::pair{narrowQafDelta / nuqta, -1.0},
                                           std::pair{wideQafDelta / nuqta, 1.0}}) {
        const auto* fitted = layout.getGlyph("qaf.isol", {.lefttatweel = reference});
        const auto* extended = layout.getGlyph("qaf.isol", {.lefttatweel = limit});
        const double expectedFloor = neutralFloor + (fitted->bbox.lly - neutralFloor) * limit / reference;
        require(std::abs(extended->width - fitted->width - (limit - reference) * nuqta) < 0.001 &&
                    std::abs(extended->bbox.lly - expectedFloor) < 0.001,
            "The qaf width and bowl floor must continue along their fitted displacements");
      }
    }
    {
      MPFont font;
      initialize(font, project);
      font.execute("fontProfile := \"portable\"; isForCoreText := true;");
      OtLayout layout(&font, true, false);
      require(font.boolVariable("isForCoreText") && font.boolVariable("isPortableProfile"),
          "isForCoreText and profile selection must remain independent");
    }
    {
      MPFont font;
      initialize(font, project);
      font.execute("fontProfile := \"invalid-profile\";");
      bool rejected = false;
      try { OtLayout layout(&font, true, false); }
      catch (const std::runtime_error& error) {
        rejected = std::string(error.what()).find("font_create failed") != std::string::npos;
      }
      require(rejected, "Unknown profile names must reject plugin construction");
    }
    checkFeatureJustification(project);
    fs::remove_all(temporary);
    std::cout << "Madina profile and justification checks passed\n";
  } catch (const std::exception& error) {
    fs::remove_all(temporary);
    std::cerr << error.what() << '\n';
    return 1;
  }
}

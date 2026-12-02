#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

#include "digitalkhatt/project/FontProfile.h"
#include "MPFont.h"
#include "madina.h"

namespace fs = std::filesystem;
using digitalkhatt::project::FontProfile;
using digitalkhatt::project::ScopedFontProfile;

static void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

static std::string read(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) throw std::runtime_error("Cannot read " + path.string());
  return {std::istreambuf_iterator<char>{file}, {}};
}

static void initialize(MPFont& font, const fs::path& project) {
  const fs::path resources{MADINA_METAFONT_RESOURCES};
  font.initialize("MPGUI:=1;" + read(resources / "mfplain.mp") +
      read(resources / "mpost.mp") + read(resources / "vmf.mp") + read(project), project);
  const auto sources = read(project.parent_path() / "glyphs.mp");
  for (std::size_t pos = 0; pos < sources.size();) {
    const auto begin = sources.find("beginchar", pos), def = sources.find("defchar", pos);
    const bool isDef = def != std::string::npos && (begin == std::string::npos || def < begin);
    const auto start = isDef ? def : begin;
    if (start == std::string::npos) break;
    const std::string ending = isDef ? "enddefchar;" : "endchar;";
    const auto end = sources.find(ending, start);
    require(end != std::string::npos, "Unterminated glyph source");
    const auto block = sources.substr(start, end + ending.size() - start);
    const auto paren = block.find('('), first = block.find(',', paren), second = block.find(',', first + 1);
    font.registerGlyphSource(block.substr(paren + 1, first - paren - 1), block,
        isDef ? "defchar" : "beginchar", std::stoi(block.substr(first + 1, second - first - 1)));
    font.execute("params[0]:=0;params[1]:=0;params[2]:=0;params[3]:=0;params[4]:=0;" + block);
    pos = end + ending.size();
  }
}

static void checkFeatureJustification(const fs::path& project) {
  MPFont font;
  initialize(font, project);
  OtLayout layout(&font, true, true);
  layout.useNormAxisValues = false;
  layout.loadLookupFile("features.fea");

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

  const int width = 16400;
  const auto shape = [&](const LineToJustify& input, JustStyle style, ShrinkType shrink) {
    return layout.justifyPage(1, width, {input}, true, false, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES,
                              {JustType::Experimental, style, shrink}, "qpc_v4_layout").front();
  };

  // Page 5 line 11 stretches with contextual kerning and six word spaces.
  const LineToJustify stretchedLine{u"فِي ٱلْا\u034Fٔ\u034Fَرْضِۚ ا\u034Fٔ\u034Fُو۟لَٰٓي\u034Fٔ\u034Fِكَ هُمُ ٱلْخَٰسِرُونَ ۝٢٧ كَيْفَ",
                                    width, LineJustification::Distribute, LineType::Line};
  require(shape(stretchedLine, JustStyle::None, ShrinkType::Standard).currentLineWidth == width,
          "Stretch spacing must distribute every remaining font unit");

  // The hamza-below kerning must be accounted for when fitting the line.
  for (const auto* text : {
           u"وَلَا يَحِيقُ ٱلْمَكْرُ ٱلسَّيِّي\u034Fٔ\u034Fُ إ\u034Fِلَّا بِا\u034Fٔ\u034Fَهْلِهِۦۚ فَهَلْ يَنظُرُونَ إ\u034Fِلَّا سُنَّتَ",
           u"مُحِيطࣱ ۝٩٢ وَيَٰقَوْمِ ٱعْمَلُوا۟ عَلَىٰ مَكَانَتِكُمْ إ\u034Fِنِّي عَٰمِلࣱۖ"}) {
    const LineToJustify lineWithKerning{text, width, LineJustification::Distribute, LineType::Line};
    const auto result = layout.justifyPage(1, width, {lineWithKerning}, false, false,
        HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES,
        {JustType::Experimental, JustStyle::None, ShrinkType::Standard}, "qpc_v4_layout").front();
    require(std::abs(result.currentLineWidth - width) <= 1,
            "Standard fitting must include contextual kerning");
  }
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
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
      require(liveLayout.lookupsIndexByName.contains("cv01") &&
                  liveLayout.lookupsIndexByName.contains("cv18"),
          "Justification must generate the production character variants");
      {
        const ScopedFontProfile profileOverride(font, FontProfile::Portable);
        OtLayout exportLayout(&font, false, true);
        require(!exportLayout.isOTVar, "Portable export must omit the justification-only SCLX axis");
        exportLayout.loadLookupFile("features.fea");
        require(font.boolVariable("isPortableProfile") &&
                    !exportLayout.lookupsIndexByName.contains("cv01") &&
                    !exportLayout.lookupsIndexByName.contains("cv18"),
            "Portable must skip the production character variant generator");
        for (const auto* tag : {"sk01", "sk02", "sk03", "sk04"})
          require(liveLayout.allFeatures.contains(tag) && !exportLayout.allFeatures.contains(tag),
              "The four sk shrink features belong to Justification");
        for (const auto* name : {"shrink1", "shrink2", "shrink3", "shrink4", "shrink1.l1", "othercalt.l2"})
          require(liveLayout.lookupsIndexByName.contains(name) && !exportLayout.lookupsIndexByName.contains(name),
              "Portable must skip the associated lookup declarations");
      }
      require(font.stringVariable("fontProfile") == "justification" &&
                  font.boolVariable("isJustificationProfile") && !font.boolVariable("isPortableProfile"),
          "OpenType export must restore the live editor profile");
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

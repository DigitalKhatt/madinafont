#pragma once
#include <optional>
#include <string>
#include <unordered_map>
#include "GlyphVis.h"
#include "Lookup.h"
#include "Subtable.h"
#include "automedina.h"

class Madina : public Automedina {
 public:
  enum class Profile { Justification, Portable };

  Madina(OtLayout* layout, MPFont* font, bool extended);
  Profile fontProfile() const { return profile_; }
  Lookup* getLookup(std::string lookupName) override;
  void prepareAnchorResolution() override;
  PairAdjustFunc getPairAdjustFunction(std::string functionName, Subtable* subtable) override;
  CalcAnchor getanchorCalcFunctions(std::string functionName, Subtable* subtable) override;
  std::optional<Point> getAnchor(const GlyphVis&, const MarkBaseSubtable&, std::string_view,
                                 const GlyphParameters&) const override;
  void generateSubstEquivGlyphs() override;
  ~Madina() {}

 private:
  struct Attachments;
  struct IntrinsicPoint {
    GlyphVis::AnchorKey key;
    std::optional<GlyphVis::AnchorKey> specific{};
    Point fallback{};
  };
  std::unordered_map<const MarkBaseSubtable*, IntrinsicPoint> intrinsicPoints_;
  std::unordered_map<std::string, MarkBaseSubtable*> smallLetterRows_;
  Profile profile_ = Profile::Justification;
  bool isForCoreText = false;
  Lookup* defaultmarkposition();
  Lookup* forsmalllalef();
  Lookup* forsmallhighwaw();
  Lookup* forhamza();
  Lookup* forheh();
  Lookup* forwaw();
  Lookup* cursivejoinrtl();
  Lookup* defaultdotmarks();
  Lookup* defaultmarkdotmarkstop();
  Lookup* defaultmarkdotmarksbottom();
  Lookup* defaultmkmk();
  Lookup* ayanumbers();
  Lookup* ayanumberskern();
  Lookup* tajweedcolorcpp();
  Lookup* glyphalternates();
  // Justification
  Lookup* shrinkstretchlt(float lt, std::string featureName);
  Lookup* shrinkstretchlt();
  void addchars();
  void generateGlyphs();
};

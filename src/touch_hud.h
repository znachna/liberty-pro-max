#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <sstream>
#include <locale>
#include <iomanip>
#include <string>
#include <string_view>

namespace touch {
// UIKit publishes one offset for the entire lower-right race readout.
// Use the actual disc frames (including safe area and editor overrides).
inline std::atomic<float> raceShift{0};
inline float PedalClearance(double left,double top,double right,double bottom) {
  if (top>.96 || bottom<.79 || right<.80 || left>.96) return 0;
  return float(std::clamp(.965-left,0.,.35));
}

// The game submits the large digit, small ordinal, total and clock in
// separate runs. Keep shadows, separators and split digits on the same grid.
inline bool RaceRun(std::u16string_view text) {
  if (text.empty() || text.size()>32) return false;
  char16_t plain[16];
  size_t n=0;
  for (size_t i=0;i<text.size();++i) {
    auto ch=text[i];
    if (ch==u'~') {
      auto end=text.find(u'~',i+1);
      if (end==text.npos) return false;
      i=end;
      continue;
    }
    if (ch==u' ') continue;
    if (n==std::size(plain)) return false;
    plain[n++]=ch>=u'a' && ch<=u'z' ? ch-32 : ch;
  }
  if (!n) return false;
  std::u16string_view s(plain,n);
  auto first=s.find_first_not_of(u"0123456789:/.,");
  if (first==s.npos) return true;
  const auto suffix=s.substr(first);
  // The Russian GXT also uses a remapped font code after the hyphen.
  if (suffix==u"ST" || suffix==u"ND" || suffix==u"RD" || suffix==u"TH" ||
      suffix==u"ER" || suffix==u"E" || suffix==u"º" || suffix==u"°" ||
      (suffix.front()==u'-' && suffix.size()<=3 && suffix.back()>=0x80)) return true;
  // Localized lap label and count, e.g. "LAP 1/3".
  return s.find(u'/')!=s.npos && s.find_first_of(u"0123456789")!=s.npos;
}

// Leave the map's message icon and both name rows unobstructed. Moving
// duplicate help offscreen keeps its original string available to scripts.
constexpr float HelpY(bool radar,bool names=false,bool duplicate=false) {
  return duplicate ? -2.f : names ? .368f : radar ? .300f : .135f;
}
inline bool OwnHelpY(float y) {
  for (auto value : {.135f,.300f,.368f,-2.f})
    if (std::abs(y-value)<.0001f) return true;
  return false;
}

// Move the game's own radar, including its health and armour rings. Edit
// position tokens only, preserving custom sizes, colours, CRLF and comments.
inline bool PlaceHud(std::string& data) {
  struct Entry { std::string_view name, xy; };
  constexpr Entry positions[] = {
    {"HUD_RADAR","0.022,0.059"},
    // Separate baselines below the mini-map. Keep the game font and fades.
    {"HUD_AREA_NAME","0.166,0.274"},
    {"HUD_STREET_NAME","0.166,0.315"},
    {"HUD_HELP_MESSAGE","0.045,0.300"},
    {"HUD_PHONE_MESSAGE_ICON","0.064,0.030"},
    {"HUD_PHONE_MESSAGE_NUMBER","0.059,0.035"},
    {"HUD_PHONE_MESSAGE_BOX","0.027,0.028"},
    {"HUD_TEXT_MESSAGE_ICON","0.027,0.242"},
    {"HUD_SLEEP_MODE_ICON","0.152,0.236"},
  };
  bool radar = false;
  for (size_t pos=0; pos<data.size();) {
    const auto end = data.find('\n',pos);
    const auto line = std::string_view(data).substr(pos,end-pos);
    const auto first = line.find_first_not_of(" \t");
    if (first!=line.npos) {
      const auto sep = line.find_first_of(" \t",first);
      for (const auto& e : positions) {
        if (sep==line.npos || line.substr(first,sep-first)!=e.name) continue;
        const auto x = line.find_first_not_of(" \t",sep);
        if (x==line.npos) break;
        const auto stop = line.find_first_of(" \t\r",x);
        if (stop==line.npos || line.substr(x,stop-x).find(',')==line.npos) break;
        data.replace(pos+x,stop-x,e.xy);
        radar |= e.name=="HUD_RADAR";
        break;
      }
    }
    const auto next = data.find('\n',pos);
    if (next==data.npos) break;
    pos = next+1;
  }
  return radar;
}

// Keep the existing hit rectangles, row pitch and translated tab widths.
// Taller letters help on a small screen. Limit horizontal growth for long
// labels and leave icons, slider sizes and language multipliers alone.
inline bool LargerMenu(std::string& data) {
  constexpr std::string_view labels[] = {
    "MID_middle_text_size","MID_2nd_menu_middle_text_size","HLP_help_text_size",
    "BRI_brief_text_size","BRI_brief_title_size","STA_stats_menu_lb_text_size",
    "STA_stats_warning_text_size","STA_stats_text_size","CNT_controller_text_size",
    "MAP_legend_text_size","SAV_TEXT_SIZE","WARNING_TEXT_SIZE","PLSET_TEXT_SIZE"
  };
  bool changed = false;
  for (size_t pos=0;pos<data.size();) {
    const auto line = data.substr(pos,data.find('\n',pos)-pos);
    std::istringstream in(line);
    in.imbue(std::locale::classic());
    std::string key;
    in >> key;
    for (const auto name : labels) {
      if (key!=name) continue;
      double x,y;
      if (!(in>>x>>y) || !(x>0 && x<=2 && y>0 && y<=2)) break;
      const size_t end = in.eof() ? line.size() : size_t(in.tellg());
      const size_t begin = line.find_first_not_of(" \t",line.find(key)+key.size());
      std::ostringstream value;
      value.imbue(std::locale::classic());
      value<<std::fixed<<std::setprecision(5)<<x*1.08<<" "<<y*1.16;
      data.replace(pos+begin,end-begin,value.str());
      changed=true;
      break;
    }
    const auto next=data.find('\n',pos);
    if (next==data.npos) break;
    pos=next+1;
  }
  return changed;
}
} // namespace touch

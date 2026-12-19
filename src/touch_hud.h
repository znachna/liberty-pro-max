#pragma once
#include <string>
#include <string_view>

namespace touch {
// Move the game's own radar, including its health and armour rings. Edit
// position tokens only, preserving custom sizes, colours, CRLF and comments.
inline bool PlaceHud(std::string& data) {
  struct Entry { std::string_view name, xy; };
  constexpr Entry positions[] = {
    {"HUD_RADAR","0.022,0.059"},
    {"HUD_HELP_MESSAGE","0.215,0.135"},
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
} // namespace touch

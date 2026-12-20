#pragma once
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace touch {
// UIKit owns no native actions. Each tap addresses one published menu,
// never the item at the same offset on the next page.
struct TrainerBridge {
  struct Row { std::string label,value; };
  struct Page { unsigned id=0; int number=0; std::string title; std::vector<Row> rows; };
  struct Tap { int row=-1,dir=0; };
  std::atomic<bool> enabled{false},open{false};
  void show() {
    std::lock_guard lock(m);
    ++revision; enabled=true;
    page={}; tap={}; open=true;
  }
  void close() {
    std::lock_guard lock(m);
    ++revision; open=false; page={}; tap={};
  }
  bool press(unsigned id,int row,int direction=0) {
    std::lock_guard lock(m);
    if (!open || !id || page.id!=id || row< -2 || row==-1 ||
        row>=int(page.rows.size()) || tap.row!=-1 || direction< -1 || direction>1) return false;
    if (direction && (row<0 || !page.rows[row].value.starts_with("<"))) return false;
    tap={row,direction};
    return true;
  }
  bool read(unsigned last,Page& out) {
    std::lock_guard lock(m);
    if (!open || !page.id || page.id==last) return false;
    out=page;
    return true;
  }
  // A generation also guards against a close and reopen during a frame.
  bool next(Tap& out,unsigned& generation) {
    std::lock_guard lock(m);
    if (!open || (page.id && tap.row==-1)) return false;
    out=tap; tap={}; generation=++revision;
    page={};
    return true;
  }
  void publish(unsigned generation,Page data) {
    std::lock_guard lock(m);
    if (!open || generation!=revision) return;
    data.id=generation;
    page=std::move(data);
  }
 private:
  std::mutex m;
  unsigned revision=0;
  Page page;
  Tap tap;
};
inline TrainerBridge trainer;
} // namespace touch

#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <utility>
#include <algorithm>
// Private transactional single-blob save protocol. No host paths accessible.
struct GuestSave {
 static constexpr size_t maxBytes=1024*1024;
 bool enabled=false, dirty=false, stagedValid=false;
 std::vector<uint8_t> committed,staged;
 bool initialize(const std::vector<uint8_t>& initial){
  if(initial.size()>maxBytes)return false;
  committed=initial;staged.clear();enabled=true;dirty=false;stagedValid=false;return true;
 }
 bool stage(const uint8_t* bytes,size_t n){
  if(!enabled||!bytes||!n||n>maxBytes)return false;
  std::vector<uint8_t> next(bytes,bytes+n);staged.swap(next);stagedValid=true;return true;
 }
 const std::vector<uint8_t>& view() const {return stagedValid?staged:committed;}
 bool writeAt(size_t offset,const uint8_t* bytes,size_t n){
  if(!enabled||!bytes||!n||offset>maxBytes||n>maxBytes-offset)return false;
  if(!stagedValid)staged=committed;
  if(offset+n>staged.size())staged.resize(offset+n,0);
  std::copy_n(bytes,n,staged.begin()+offset);stagedValid=true;return true;
 }
 bool resize(size_t n){
  // Empty persisted records are intentionally unsupported by the disk format.
  if(!enabled||!n||n>maxBytes)return false;
  if(!stagedValid)staged=committed;
  staged.resize(n,0);stagedValid=true;return true;
 }
 bool commit(){if(!enabled||!stagedValid)return false;committed.swap(staged);staged.clear();stagedValid=false;dirty=true;return true;}
 void discard(){staged.clear();stagedValid=false;}
};

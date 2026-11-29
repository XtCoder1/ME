#pragma once
#include <stdint.h>


class Bitmap
{
public:

  enum { NUM = 64 };
  
  void set(unsigned i)   { map_ |= (1ULL << i); }
  void clear(unsigned i) { map_ &= ~(1ULL << i); }
  bool isEmpty() const   { return map_ != 0; }
  
  void setHead(unsigned i) { head_ = i; }

  unsigned getFirst() const
  {
    uint64_t temp = map_ & (~0ULL << head_);
    return temp != 0 ? __builtin_ctzll(temp) : __builtin_ctzll(map_);
  }
  
  unsigned getLast() const
  {
    uint64_t temp = map_ & ((1ULL << head_) - 1);
    return 63 - (temp != 0 ? __builtin_clzll(temp) : __builtin_clzll(map_));
  }

 private:
  
  unsigned head_ = 0;
  uint64_t map_  = 0;
};


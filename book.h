#pragma once
#include <map>
#include "bitmap.h"


struct Order;
class  OrderPool;
struct Request;


struct Level
{
  uint32_t qty_      = 0;
  uint32_t firstIdx_ = UINT32_MAX;
  uint32_t lastIdx_  = UINT32_MAX;
};


class Side
{
public:

  Side(bool isBid)
    : priceLimit_(isBid ? INT64_MAX : 0), priceSign_(isBid ? -1 : 1) { }
  
  void setOrdPool(OrderPool* pool) { ordPool_ = pool; }
  
  uint32_t match(const Request& req);
  void     add(const Request& req, uint32_t qty);
  void     rem(const Request& req, Order& ord);
  
private:

  void remOrd(Order& ord);
  void setTop(uint64_t price);
  void remTop();

  uint64_t price2Impl(uint64_t price) const
  {
    return (price - priceLimit_) * priceSign_;
  }

  uint64_t impl2Price(uint64_t implPrice) const
  {
    return implPrice * priceSign_ + priceLimit_;
  }

  
  int64_t                   priceLimit_;
  int64_t                   priceSign_;
  OrderPool*                ordPool_;

  uint16_t                  topIdx_;
  uint64_t                  topPrice_;
  Bitmap                    lvlsMap_;
  Level                     lvls_[Bitmap::NUM];
  std::map<uint64_t, Level> price2Lvl_;
};


struct Book
{
  Side sides_[2] = {false, true}; // [0] - ask, [1] - bid
};



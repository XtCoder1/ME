#pragma once
#include <vector>


struct alignas(32) Order
{
  enum Attr : uint8_t
  {
    ATTR_BUY       = 1,
    ATTR_SELL      = 2,
    ATTR_LIMIT     = 4,
    ATTR_IOC       = 8,
    ATTR_GTC       = 16,
    ATTR_POST_ONLY = 32
  };

  uint64_t      id_;
  struct Level* lvl_;
  uint32_t      nextIdx_;
  uint32_t      prevIdx_;
  uint32_t      qty_;
  uint8_t       attr_;
  uint8_t       _[3];
};


struct OrderAux
{
  uint32_t acctId_;
  uint32_t tcpSessId_;
  uint32_t lastSeq_;
};


class OrderPool
{
public:

  OrderPool(uint32_t maxOrds)
  {
    pool_.reserve(maxOrds);
    poolAux_.reserve(maxOrds);
  }
  
  uint32_t getIdx(const Order& ord) const
  {
    return &ord - pool_.data();
  } 

  Order* getOrd(uint64_t id)
  {
    uint32_t idx = (uint32_t)id;
    return (idx < pool_.size() && pool_[idx].id_ == id) ? &pool_[idx] : NULL;
  }

  Order* getOrd(uint32_t idx)
  {
    return idx < pool_.size() ? &pool_[idx] : NULL;
  }

  OrderAux& getAux(const Order& ord)
  {
    return poolAux_[getIdx(ord)];
  }
  
  uint32_t alloc()
  {
    uint32_t idx;
    
    if( freeIdx_ == UINT32_MAX )
    {
      if( lastIdx_ == UINT32_MAX )
        return UINT32_MAX;
      
      idx = ++lastIdx_;
    }
    else
    {
      idx      = freeIdx_;
      freeIdx_ = pool_[idx].nextIdx_;
    }

    Order&    ord = pool_[idx];
    OrderAux& aux = poolAux_[idx];

    aux.lastSeq_ += aux.lastSeq_ == UINT32_MAX ? 2 : 1; // skip 0
    ord.id_       = ((uint64_t)aux.lastSeq_ << 32) | idx;
    ord.nextIdx_  = UINT32_MAX;
    ord.prevIdx_  = UINT32_MAX;
    
    return idx;
  }
  
  void free(Order& ord)
  {
    ord.id_      = 0;
    ord.nextIdx_ = freeIdx_;
    freeIdx_     = getIdx(ord);
  }

private:

  uint32_t              lastIdx_ = 0;
  uint32_t              freeIdx_ = UINT32_MAX;
  std::vector<Order>    pool_;
  std::vector<OrderAux> poolAux_;
};


#include "book.h"
#include "engine.h"
#include "order.h"


//*******************************************************************************
//
// Interface functions
//
//*******************************************************************************
uint32_t Side::match(const Request& req)
{
  bool     isLimit  = (req.attr_ & Order::ATTR_LIMIT) != 0;
  uint64_t reqPrice = isLimit ? UINT64_MAX : price2Impl(req.price_);
  uint32_t leftQty  = req.qty_;
  
  auto isMatch = [this](uint64_t reqPrice)
  {
    return !lvlsMap_.isEmpty() & (topPrice_ <= reqPrice);
  };

  if( !isMatch(reqPrice) )
    return leftQty;
  
  if( (req.attr_ & Order::ATTR_POST_ONLY) != 0 )
  {
    Engine::inst_s()->sendOrderCan(req, "POST ONLY");
    return 0;
  }

  do
  {
    for(Order* ord = ordPool_->getOrd(lvls_[topIdx_].firstIdx_);
        ord != NULL; ord = ordPool_->getOrd(ord->nextIdx_))
    {
      const OrderAux& aux       = ordPool_->getAux(*ord);
      uint32_t        fillQty   = std::min(ord->qty_, leftQty);
      uint64_t        fillPrice = impl2Price(topPrice_);
      
      if( req.acctId_ == aux.acctId_ ) // SMP - cancel newest
      {
        Engine::inst_s()->sendOrderCan(req, "SMP");
        return 0;
      }
      
      Engine::inst_s()->sendFill(aux.tcpSessId_, ord->id_,
                                 fillQty, fillPrice, true); // to public MD, maker
      Engine::inst_s()->sendFill(req.tcpSessId_, req.reqId_,
                                 fillQty, fillPrice);       // to taker

      if( fillQty == ord->qty_ )
        remOrd(*ord);
      else
        ord->lvl_->qty_ -= fillQty;
      
      if( fillQty == leftQty )
        return 0;

      leftQty -= fillQty;
    }
  }
  while( isMatch(reqPrice) );
  
  return leftQty;
}


void Side::add(const Request& req, uint32_t qty)
{
  uint32_t ordIdx = ordPool_->alloc();
  if( ordIdx == UINT32_MAX )
    return Engine::inst_s()->sendReject(req, "internal order limit");
  
  Level*   lvl      = NULL;
  uint64_t reqPrice = price2Impl(req.price_);

  if( lvlsMap_.isEmpty() | (reqPrice < topPrice_) )
    setTop(reqPrice);
  else if( reqPrice - topPrice_ > Bitmap::NUM - 1 ) // outside of fast levels
    lvl = &price2Lvl_[reqPrice];

  if( lvl == NULL )
  {
    unsigned idx = (topIdx_ + reqPrice - topPrice_) % Bitmap::NUM;
    
    lvl = lvls_ + idx;
    lvlsMap_.set(idx);
  }

  Order* ord = ordPool_->getOrd(ordIdx);
  ord->lvl_      = lvl;
  ord->prevIdx_  = lvl->lastIdx_;
  ord->qty_      = qty;
  ord->attr_     = req.attr_;
  
  OrderAux& aux = ordPool_->getAux(*ord);
  aux.acctId_    = req.acctId_;
  aux.tcpSessId_ = req.tcpSessId_;

  if( lvl->firstIdx_ == UINT32_MAX )
    lvl->firstIdx_ = ordIdx;
  else
    ordPool_->getOrd(lvl->lastIdx_)->nextIdx_ = ordIdx;

  lvl->qty_    += ord->qty_;
  lvl->lastIdx_ = ordIdx;

  Engine::inst_s()->sendOrderAck(req, ord->id_);
}


void Side::rem(const Request& req, Order& ord)
{
  remOrd(ord);
  
  Engine::inst_s()->sendCancelAck(req);
}


//*******************************************************************************
//
// Internal functions
//
//*******************************************************************************
void Side::remOrd(Order& ord)
{
  Level* lvl = ord.lvl_;
  
  lvl->qty_ -= ord.qty_;

  if( ord.prevIdx_ == UINT32_MAX )
    lvl->firstIdx_ = ord.nextIdx_;
  else
    ordPool_->getOrd(ord.prevIdx_)->nextIdx_ = ord.nextIdx_;

  if( ord.nextIdx_ == UINT32_MAX )
    lvl->lastIdx_ = ord.prevIdx_;
  else
    ordPool_->getOrd(ord.nextIdx_)->prevIdx_ = ord.prevIdx_;
  
  if( ord.nextIdx_ == UINT32_MAX )
  {
    lvl->lastIdx_ = UINT32_MAX;
  
    if( lvl == lvls_ + topIdx_ )
      remTop();
    else if( lvls_ <= lvl && lvl < lvls_ + Bitmap::NUM )
      lvlsMap_.clear(lvl - lvls_);

    // keep empty levels in map, they'll be removed in remTop()
  }
    
  ordPool_->free(ord);  
}


void Side::setTop(uint64_t price)
{
  uint64_t priceDiff = topPrice_ - price;
  
  // make space - move levels at the tail to the map
  while( !lvlsMap_.isEmpty() )
  {
    uint32_t lastIdx = lvlsMap_.getLast();

    if( priceDiff < (topIdx_ + Bitmap::NUM - lastIdx) % Bitmap::NUM )
      break;

    uint64_t lvlPrice = topPrice_ + (lastIdx + Bitmap::NUM - topIdx_) % Bitmap::NUM;
    Level&   mapLvl   = price2Lvl_[lvlPrice];

    mapLvl = lvls_[lastIdx]; // POD struct

    for(Order* ord = ordPool_->getOrd(mapLvl.firstIdx_);
        ord != NULL; ord = ordPool_->getOrd(ord->nextIdx_))
      ord->lvl_ = &mapLvl;

    lvlsMap_.clear(lastIdx);
  }

  topIdx_   = (topIdx_ + Bitmap::NUM - priceDiff) % Bitmap::NUM;
  topPrice_ = price;
  
  lvlsMap_.setHead(topIdx_);
}


void Side::remTop()
{
  lvlsMap_.clear(topIdx_);

  uint32_t topIdx   = lvlsMap_.getFirst();
  uint64_t topPrice = topPrice_ + (topIdx + Bitmap::NUM - topIdx_) % Bitmap::NUM;
  uint64_t maxPrice = lvlsMap_.isEmpty() ? UINT64_MAX : (topPrice + Bitmap::NUM - 1);

  lvlsMap_.setHead(topIdx);
  
  // move levels from the map into the newly opened space at the tail
  for(auto iter = price2Lvl_.begin(); iter != price2Lvl_.end(); )
  {
    if( iter->second.firstIdx_ != UINT32_MAX ) // ignore empty levels
    {  
      if( maxPrice < iter->first )
        break;

      if( maxPrice == UINT64_MAX )
      {
        topPrice = iter->first;
        maxPrice = topPrice + Bitmap::NUM - 1;
      }
    
      uint32_t idx = (topIdx + iter->first - topPrice) % Bitmap::NUM;
      Level&   lvl = lvls_[idx];
      
      lvl = iter->second; // POD struct

      for(Order* ord = ordPool_->getOrd(lvl.firstIdx_);
          ord != NULL; ord = ordPool_->getOrd(ord->nextIdx_))
        ord->lvl_ = &lvl;

      lvlsMap_.set(idx);
    }
    
    price2Lvl_.erase(iter++);
  }

  topIdx_   = topIdx;
  topPrice_ = topPrice;
}


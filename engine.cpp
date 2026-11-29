#include "engine.h"


Engine* Engine::eng_s;


Engine::Engine() : ordPool_(MAX_ORDERS)
{
  for(int i = 0; i < NUM_SYMBOLS; ++i)
  {
    books_[i].sides_[0].setOrdPool(&ordPool_);
    books_[i].sides_[1].setOrdPool(&ordPool_);
  }

  eng_s = this;
}


void Engine::procOrder(const Request& req, Book& bk)
{
  if( req.ordId_ != 0 && !procCancel(req, bk) )
    return;

  int sideIdx = req.attr_ & Order::ATTR_BUY;

  uint32_t leftQty = bk.sides_[sideIdx ^ 1].match(req);

  if( leftQty == 0 )
    return;
    
  if( (req.attr_ & Order::ATTR_IOC) != 0 )
    return sendOrderCan(req, "IOC");

  bk.sides_[sideIdx].add(req, leftQty);
}


bool Engine::procCancel(const Request& req, Book& bk)
{
  Order* ord = ordPool_.getOrd(req.ordId_);

  if( ord == NULL )
  {
    sendReject(req, "not found");
    return false;
  }

  OrderAux& aux = ordPool_.getAux(*ord);
  
  if( aux.acctId_ != req.acctId_ )
  {
    sendReject(req, "invalid account");
    return false;
  }

  int sideIdx = req.attr_ & Order::ATTR_BUY;
  
  bk.sides_[sideIdx].rem(req, *ord);
  
  return true;
}


void Engine::sendOrderAck(const Request& req, uint64_t ordId)
{
  // mulicast new order on MD feed
  // tcp order ack to req.tcpSessId_
}


void Engine::sendCancelAck(const Request& req)
{
  // mulicast cancel on MD feed
  // tcp cancel ack to req.tcpSessId_
}


void Engine::sendOrderCan(const Request& req, const char* msg)
{
  // tcp order cancelation to req.tcpSessId_
}


void Engine::sendReject(const Request& req, const char* msg)
{
  // tcp order/cancel reject to req.tcpSessId_
}


void Engine::sendFill(uint32_t tcpSessId, uint32_t id, uint32_t qty, uint64_t price,
                      bool isMd)
{
  // mulicast fill on MD feed (if isMd set)
  // tcp fill to maker/taker to tcpSessId
}


int main()
{
  Engine eng;
  
  return 0;
}

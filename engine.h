#pragma once
#include "book.h"
#include "order.h"


struct Request
{
  uint64_t ordId_;
  uint32_t reqId_;
  uint32_t secId_;
  uint32_t acctId_;
  uint32_t tcpSessId_;

  uint64_t price_;
  uint32_t qty_;
  uint8_t  attr_;
};


class Engine
{
public:

  Engine();
  
  // requests
  void procOrder(const Request& req)
  {
    procOrder(req, books_[req.secId_ % NUM_SYMBOLS]);
  }
  
  void procCancel(const Request& req)
  {
    procCancel(req, books_[req.secId_ % NUM_SYMBOLS]);
  }
  
  void sendOrderAck(const Request& req, uint64_t ordId);
  void sendCancelAck(const Request& req);
  void sendOrderCan(const Request& req, const char* msg);
  void sendReject(const Request& req, const char* msg);
  void sendFill(uint32_t tcpSessId, uint32_t id, uint32_t qty, uint64_t price,
                bool isMd = false);

  static Engine* inst_s() { return eng_s; }

private:
  
  enum { NUM_SYMBOLS = 256, MAX_ORDERS = 8192 };

  void procOrder(const Request& req, Book& bk);
  bool procCancel(const Request& req, Book& bk);

  
  Book      books_[NUM_SYMBOLS];
  OrderPool ordPool_;

  static Engine* eng_s;  
};

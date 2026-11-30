# ME
Simple matching engine

Write a matching engine in 2 hours. I like when people have a sense of humor.

Had some time over the weekend to spend, so put together some basic ideas. This is just the core of the engine. No messaging, protocols, communications, statistics, testing framework, etc. The design tries to address the basic performance, both latency and throughput, concerns. The engine supports multiple books/symbols in a single threaded process. Multiple instances of this can run on different cores and fed from different hardware ring buffers to shard and scale further. It can also be used across multiple locations and remote submission as this is more of a communication layer concern. The engine processing is fully deterministic and repeatable with guaranteed ordering. Most of the points in Parts 1, 2 and 3 were taken into account. 

The basic idea is a 2 tier design with the fast array of inside price levels with a bitmap indicating presence and a regular red-black tree map for the further away levels. Attention was paid to cache utilization, temporal and spacial locality, code simplicity and readability. Most of the parameters (num fast levels, num symbols, num orders, etc) can be trivially expanded. 

A few thoughts about structure used:

Bitmap:   basic presence logic that can be scaled from 64 to 4096 (2 layers) or 256K (3 layers). Supports circular use case. [bitmap.h, O(1)]
  
Order:    stores min necessary data in a memory friendly layout with some less used aux data in a separate array. It support double linked list
          usage. This is preferred over e.g. std::link as no need for separate nodes allocation in multitple separate memory locations. [order.h]
          
OrderMap: preallocated orders' pool with LIFO objects reuse. [order.h, O(1)]

Side:     uses fast array for the top levels of a book and std::map for the rest of the orders. As most trading volume happens closer to the top of 
          the book this approach deals efficiently with the majority of order traffic while simultaneously supporting full order flow. To improve
          the spacial locality by reducing the code footprint the negative prices are used for the BID side. Array/map are dynamically mainatined
          to support the moving market prices. The array is used as circular ring to avoid any movement of levels when the market moves.
          [book.h/cpp, top levels O(1), other levels O(log(N)), orders O(N), cancels O(1)]
          
Engine:   top level structure that handles incoming requests, dispatching them to books and sending the replies to the clients. [engine.h/cpp]
          

# C++ Order Book — Financial Exchange Matching Engine

## Project Overview / プロジェクト概要 / 项目简介

**English**  
A high-performance order book engine for a financial exchange, implemented in C++17.  
Supports LIMIT / MARKET / STOP order types and two matching algorithms: FIFO (time priority) and Pro-rata (volume proportional).  
Uses `std::map + std::deque` for efficient price-level management with O(log n) access.

**日本語**  
C++17 で実装した金融取引所の注文板（Order Book）エンジン。  
LIMIT / MARKET / STOP の3注文種別と、FIFO・Pro-rata の2マッチングアルゴリズムを実装。  
STL の `std::map + std::deque` を活用した効率的な Price-Level 管理。

**中文**  
使用 C++17 实现的金融交易所撮合引擎（Order Book）。  
支持 LIMIT / MARKET / STOP 三类订单，以及 FIFO（时间优先）和 Pro-rata（成交量比例）两种撮合算法。  
基于 `std::map + std::deque` 实现高效价格档位管理，时间复杂度 O(log n)。

## Tech Stack / 技術スタック / 技术栈

- **Language / 言語 / 语言**: C++17
- **Build / ビルド / 构建**: CMake
- **Data Structures / データ構造 / 数据结构**: `std::map` (price sort) + `std::deque` (FIFO queue)

## Architecture / アーキテクチャ / 架构

```
OrderBook
├── bids: map<double, deque<Order>>  高値優先 (rbegin = best bid)
├── asks: map<double, deque<Order>>  安値優先 (begin  = best ask)
└── stopOrders: deque<Order>

Order
├── Type: BUY / SELL
├── OrderType: MARKET / LIMIT / STOP
└── price, quantity, stopPrice, timestamp (ms epoch), orderId
```

## Key Implementation / 核心実装ポイント / 核心实现

### Matching Algorithms / マッチングアルゴリズム / 撮合算法
- **FIFO**: Orders at the same price level are matched oldest-first (time priority)
- **Pro-rata**: Orders at the same price level are filled proportionally by volume

### Stop Order Handling / Stop注文処理 / 止损单处理
Stop orders are automatically converted to MARKET orders when the trigger price is hit, recursively calling `addOrder()`.

### Price Level Management / 価格帯管理 / 价格档位管理
`std::map` ascending order is exploited — bids use reverse iterator for best bid, asks use forward iterator for best ask, both O(log n).

## Source Files / 保留コードファイル一覧 / 源码文件

| File | Description |
|---|---|
| `src/orderbook.h` | Order / OrderBook class definitions |
| `src/orderbook.cpp` | Matching logic (FIFO / Pro-rata) |
| `src/main.cpp` | Entry point and demo |
| `CMakeLists.txt` | Build configuration |

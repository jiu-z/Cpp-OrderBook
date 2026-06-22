/*
 * Order Book Engine — Demo / Integration Test
 *
 * Demonstrates FIFO and Pro-rata matching algorithms with a mix of
 * LIMIT, MARKET, and STOP orders to verify correct behavior.
 *
 * Build:
 *   mkdir -p build && cd build
 *   cmake .. && make
 *   ./orderbook_demo
 */
#include "orderbook.h"
#include <cassert>
#include <iostream>

static void demo_fifo() {
    std::cout << "\n=== FIFO Matching Demo ===\n";
    OrderBook book("FIFO");

    // Place two buy limit orders at the same price
    Order bid1; bid1.type = Order::BUY; bid1.orderType = Order::LIMIT;
    bid1.price = 100.0; bid1.quantity = 10;
    Order bid2; bid2.type = Order::BUY; bid2.orderType = Order::LIMIT;
    bid2.price = 100.0; bid2.quantity = 20;

    book.addOrder(bid1);
    book.addOrder(bid2);

    // A single sell order should match FIFO: oldest bid first
    Order ask; ask.type = Order::SELL; ask.orderType = Order::LIMIT;
    ask.price = 100.0; ask.quantity = 15;
    book.addOrder(ask);   // Should consume all of bid1 (10) + 5 from bid2

    book.dispBids();
    book.dispAsks();
}

static void demo_prorata() {
    std::cout << "\n=== Pro-rata Matching Demo ===\n";
    OrderBook book("PRORATA");

    Order bid1; bid1.type = Order::BUY; bid1.orderType = Order::LIMIT;
    bid1.price = 50.0; bid1.quantity = 30;

    Order bid2; bid2.type = Order::BUY; bid2.orderType = Order::LIMIT;
    bid2.price = 50.0; bid2.quantity = 10;

    book.addOrder(bid1);
    book.addOrder(bid2);

    // Sell 20 units — distributed 75% to bid1 (30/40 * 20 = 15) and 25% to bid2 (10/40 * 20 = 5)
    Order ask; ask.type = Order::SELL; ask.orderType = Order::LIMIT;
    ask.price = 50.0; ask.quantity = 20;
    book.addOrder(ask);

    book.dispBids();
}

static void demo_stop_order() {
    std::cout << "\n=== STOP Order Trigger Demo ===\n";
    OrderBook book("FIFO");

    Order ask; ask.type = Order::SELL; ask.orderType = Order::LIMIT;
    ask.price = 90.0; ask.quantity = 5;
    book.addOrder(ask);

    // STOP BUY at stopPrice=90: triggers when best ask drops to 90
    Order stop; stop.type = Order::BUY; stop.orderType = Order::STOP;
    stop.stopPrice = 90.0; stop.quantity = 5;
    book.addOrder(stop);  // Should trigger immediately — converts to MARKET and matches

    book.dispBids();
    book.dispAsks();
}

static void demo_market_order() {
    std::cout << "\n=== MARKET Order Demo ===\n";
    OrderBook book("FIFO");

    Order ask; ask.type = Order::SELL; ask.orderType = Order::LIMIT;
    ask.price = 120.0; ask.quantity = 10;
    book.addOrder(ask);

    // MARKET BUY: takes the best available ask price
    Order mkt; mkt.type = Order::BUY; mkt.orderType = Order::MARKET;
    mkt.quantity = 10;
    book.addOrder(mkt);

    book.dispBids();
    book.dispAsks();
}

int main() {
    demo_fifo();
    demo_prorata();
    demo_stop_order();
    demo_market_order();

    std::cout << "\n✅ All demos completed.\n";
    return 0;
}

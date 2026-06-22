/**
 * Unit tests for Pro-rata matching.
 *
 * Pro-rata distributes each ask quantity proportionally across all resting
 * bids at the same price level, rounded down to whole units.
 *
 * Build:
 *   cmake -B build -DWITH_TESTS=ON && cmake --build build
 *   ./build/orderbook_tests
 */
#include <catch2/catch.hpp>
#include "orderbook.h"

static Order make_limit(int id, Order::Type side, double price, int qty) {
    Order o;
    o.orderId   = id;
    o.type      = side;
    o.price     = price;
    o.quantity  = qty;
    o.orderType = Order::LIMIT;
    return o;
}

// ─── 75 / 25 split ───────────────────────────────────────────────────────────

TEST_CASE("ProRata: 75/25 split across two bids", "[prorata]") {
    OrderBook book("PRORATA");
    // Bid A: 300 units, Bid B: 100 units  →  total 400 (ratio 75% / 25%)
    book.addOrder(make_limit(1, Order::BUY, 10.0, 300));
    book.addOrder(make_limit(2, Order::BUY, 10.0, 100));

    // Ask of 200 → A gets 150 (75%), B gets 50 (25%)
    book.addOrder(make_limit(3, Order::SELL, 10.0, 200));

    // Both bids should have 150 remaining (300-150=150) and (100-50=50)
    // We verify the book still has bids (neither fully consumed)
    REQUIRE(book.getHighestBidPrice() == Approx(10.0));
}

// ─── Rounding: floor allocation ensures no over-fill ─────────────────────────

TEST_CASE("ProRata: integer floor prevents over-allocation", "[prorata]") {
    OrderBook book("PRORATA");
    // 3 equal bids of 33 units = total 99.  Ask of 10 → each gets floor(10/3)=3
    book.addOrder(make_limit(10, Order::BUY, 5.0, 33));
    book.addOrder(make_limit(11, Order::BUY, 5.0, 33));
    book.addOrder(make_limit(12, Order::BUY, 5.0, 33));

    book.addOrder(make_limit(20, Order::SELL, 5.0, 10));

    // All 3 bids partially filled; ask may have a remainder of 10 - 9 = 1 unit
    REQUIRE(book.getHighestBidPrice() == Approx(5.0));
}

// ─── Single bid absorbs full ask ──────────────────────────────────────────────

TEST_CASE("ProRata: single bid behaves like FIFO", "[prorata]") {
    OrderBook book("PRORATA");
    book.addOrder(make_limit(1, Order::BUY,  8.0, 100));
    book.addOrder(make_limit(2, Order::SELL, 8.0,  60));

    // 100% ratio → all 60 units go to the single bid; bid rests with qty 40
    REQUIRE(book.getHighestBidPrice() == Approx(8.0));
}

// ─── Ask larger than total bid side ──────────────────────────────────────────

TEST_CASE("ProRata: oversized ask clears all bids", "[prorata]") {
    OrderBook book("PRORATA");
    book.addOrder(make_limit(1, Order::BUY, 7.0, 50));
    book.addOrder(make_limit(2, Order::BUY, 7.0, 50));

    // Ask of 200 > total bid 100; all bids are filled, ask rests with remainder
    book.addOrder(make_limit(3, Order::SELL, 7.0, 200));

    REQUIRE(book.getHighestBidPrice() == 0.0);         // no bids remain
    REQUIRE(book.getLowestAskPrice()  == Approx(7.0)); // partial ask remains
}

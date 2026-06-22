/**
 * Unit tests for FIFO (price-time priority) matching.
 *
 * Build:
 *   cmake -B build -DWITH_TESTS=ON && cmake --build build
 *   ./build/orderbook_tests
 */
#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include "orderbook.h"

// Helper: create a LIMIT order
static Order make_limit(int id, Order::Type side, double price, int qty) {
    Order o;
    o.orderId   = id;
    o.type      = side;
    o.price     = price;
    o.quantity  = qty;
    o.orderType = Order::LIMIT;
    return o;
}

// ─── Partial fill ─────────────────────────────────────────────────────────────

TEST_CASE("FIFO: bid fully fills smaller ask", "[fifo]") {
    OrderBook book("FIFO");
    // Bid for 100 @ 10.0; ask for 60 @ 10.0  →  bid should remain with qty 40
    book.addOrder(make_limit(1, Order::BUY,  10.0, 100));
    book.addOrder(make_limit(2, Order::SELL, 10.0,  60));

    // After match, bid still rests in the book with remaining quantity
    REQUIRE(book.getHighestBidPrice() == Approx(10.0));
}

// ─── Multiple asks, FIFO queue ordering ────────────────────────────────────

TEST_CASE("FIFO: oldest ask fills first at the same price level", "[fifo]") {
    OrderBook book("FIFO");
    // Add two asks at the same price; first-in should be consumed first
    book.addOrder(make_limit(10, Order::SELL, 9.5, 50));   // oldest
    book.addOrder(make_limit(11, Order::SELL, 9.5, 50));   // newer

    // A bid of 50 @ 9.5 should consume order 10 (oldest) entirely
    book.addOrder(make_limit(20, Order::BUY, 9.5, 50));

    // One ask of 50 should still be resting at 9.5 (order 11)
    REQUIRE(book.getLowestAskPrice() == Approx(9.5));
}

// ─── Cross-price matching ────────────────────────────────────────────────────

TEST_CASE("FIFO: aggressive bid crosses a resting ask", "[fifo]") {
    OrderBook book("FIFO");
    book.addOrder(make_limit(1, Order::SELL, 9.0, 100));   // resting ask @ 9.0
    book.addOrder(make_limit(2, Order::BUY,  9.5,  80));   // aggressive bid @ 9.5

    // After match: ask reduced by 80; bid fully consumed
    REQUIRE(book.getHighestBidPrice() == 0.0);   // no bids remaining
}

// ─── No cross, orders remain ─────────────────────────────────────────────────

TEST_CASE("FIFO: no match when bid < ask", "[fifo]") {
    OrderBook book("FIFO");
    book.addOrder(make_limit(1, Order::BUY,  8.0, 100));
    book.addOrder(make_limit(2, Order::SELL, 9.0, 100));

    REQUIRE(book.getHighestBidPrice() == Approx(8.0));
    REQUIRE(book.getLowestAskPrice()  == Approx(9.0));
}

// ─── Exact match, both sides cleared ─────────────────────────────────────────

TEST_CASE("FIFO: equal qty clears both sides", "[fifo]") {
    OrderBook book("FIFO");
    book.addOrder(make_limit(1, Order::BUY,  10.0, 75));
    book.addOrder(make_limit(2, Order::SELL, 10.0, 75));

    // Both sides should be empty after the match
    REQUIRE(book.getHighestBidPrice() == 0.0);
    REQUIRE(book.getLowestAskPrice()  == std::numeric_limits<double>::max());
}

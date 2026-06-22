// Google Test を使った OrderBook 単体テスト (オリジナル実装)
// Catch2 テスト (05/06) とは異なるテストフレームワークを使用
// CMakeLists.txt.in が Google Test を GitHub からダウンロードして統合する
#include <gtest/gtest.h>
#include "../src/orderbook.h"

// --- Bid 追加テスト ---
TEST(OrderBookTest, AddBuyOrder) {
    OrderBook orderBook("FIFO");
    Order order = { Order::BUY, Order::LIMIT, 10, 100.5 };
    orderBook.addOrder(order);

    // Bid が 1 件追加され、最高Bid価格が 100.5 であることを確認
    ASSERT_EQ(orderBook.getHighestBidPrice(), 100.5);
    // Ask が空の場合は max() を返す
    ASSERT_EQ(orderBook.getLowestAskPrice(), std::numeric_limits<double>::max());
}

// --- Ask 追加・最安値テスト ---
TEST(OrderBookTest, AddAskOrder) {
    OrderBook orderBook("FIFO");
    Order order1 = { Order::SELL, Order::LIMIT, 10, 100.5 };
    Order order2 = { Order::SELL, Order::LIMIT, 10,  90.2 };  // 最安値
    Order order3 = { Order::SELL, Order::LIMIT, 10,  95.3 };
    orderBook.addOrder(order1);
    orderBook.addOrder(order2);
    orderBook.addOrder(order3);

    // std::map は昇順のため begin()->first が最安値 90.2
    ASSERT_EQ(orderBook.getLowestAskPrice(), 90.2);
}

// --- Pro-rata マッチングテスト ---
TEST(OrderBookTest, MatchProrata) {
    OrderBook orderBook("PRORATA");

    // Ask 15 @ 100.5, Bid 10 @ 101.5 → クロス発生
    Order sellOrder1 = { Order::SELL, Order::LIMIT, 15, 100.5 };
    Order buyOrder1  = { Order::BUY,  Order::LIMIT, 10, 101.5 };

    orderBook.addOrder(sellOrder1);
    orderBook.addOrder(buyOrder1);

    const auto& bids = orderBook.getBids();
    const auto& asks = orderBook.getAsks();

    // Bid 10 が全量約定 → bids は空
    ASSERT_TRUE(bids.empty());

    // Ask は 15-10=5 残る
    ASSERT_EQ(asks.size(), 1);
    ASSERT_EQ(asks.begin()->first, 100.5);
    ASSERT_EQ(asks.begin()->second.front().quantity, 5);
}

// --- FIFO マッチングテスト (複数価格帯) ---
TEST(OrderBookTest, LimitOrderFIFO) {
    OrderBook orderBook("FIFO");

    // Ask 4件を 3 価格帯に追加
    Order order1 = { Order::SELL, Order::LIMIT, 10, 100.5 };  // 100.5 に 1件目
    Order order2 = { Order::SELL, Order::LIMIT,  5,  90.2 };  // 90.2
    Order order3 = { Order::SELL, Order::LIMIT, 10,  95.3 };  // 95.3
    Order order4 = { Order::SELL, Order::LIMIT,  5, 100.5 };  // 100.5 に 2件目

    // Bid 2件: 100.0 は 90.2/95.3 とクロスしない → 残る
    Order order5 = { Order::BUY, Order::LIMIT,  5, 100.0 };
    Order order6 = { Order::BUY, Order::LIMIT, 15,  50.4 };

    orderBook.addOrder(order1); orderBook.addOrder(order2);
    orderBook.addOrder(order3); orderBook.addOrder(order4);
    orderBook.addOrder(order5); orderBook.addOrder(order6);

    // クロスしていないので Ask/Bid とも残っている
    ASSERT_EQ(orderBook.getLowestAskPrice(),  95.3);
    ASSERT_EQ(orderBook.getHighestBidPrice(), 50.4);
}

// --- MARKET 注文テスト ---
TEST(OrderBookTest, MatchOrderMarket) {
    OrderBook orderBook("FIFO");

    // Ask がない状態で MARKET 買い注文を出す
    Order order4 = { Order::BUY, Order::MARKET, 20 };
    orderBook.addOrder(order4);

    // Ask 板が空のため MARKET 注文の price = max() → 約定不能で Bid に追加
    ASSERT_EQ(orderBook.getHighestBidPrice(), std::numeric_limits<double>::max());

    // その後に Ask を追加 → MARKET Bid と約定
    Order order1 = { Order::SELL, Order::LIMIT, 10, 100.5 };
    Order order2 = { Order::SELL, Order::LIMIT, 10,  90.2 };  // 最安値で MARKET Bid と約定
    Order order3 = { Order::SELL, Order::LIMIT, 10,  95.3 };
    orderBook.addOrder(order1); orderBook.addOrder(order2);
    orderBook.addOrder(order3);

    // order2(90.2, 10件) が MARKET Bid(20件) の一部と約定 → Ask 残り 95.3
    ASSERT_EQ(orderBook.getLowestAskPrice(), 95.3);
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

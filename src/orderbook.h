#ifndef ORDER_BOOK_H
#define ORDER_BOOK_H

#include <algorithm>
#include <chrono>
#include <deque>
#include <iostream>
#include <limits>
#include <map>

static int sNextId = 0;

class Order {
public:
    enum Type { BUY, SELL };
    enum OrderType { MARKET, LIMIT, STOP };

    Type type;
    OrderType orderType { LIMIT };
    int quantity;
    double price { };
    double stopPrice { };
    uint64_t timestamp = timeSinceEpochMillisec();
    int orderId = sNextId++;

    bool operator==(const Order& other) const { return orderId == other.orderId; }

    static uint64_t timeSinceEpochMillisec() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    }
};

class OrderBook {
private:
    std::string allocation; // Matching strategy: "FIFO" or "PRORATA"
    std::map<double, std::deque<Order>> bids; // Buy orders (price → queue)
    std::map<double, std::deque<Order>> asks; // Sell orders (price → queue)
    std::deque<Order> stopOrders;

    void matchOrdersFIFO(std::deque<Order>& bidOrders, std::deque<Order>& askOrders);
    void matchOrdersProRata(std::deque<Order>& bidOrders, std::deque<Order>& askOrders);
    void executeTrade(Order& bidOrder, Order& askOrder, int quantity);
    void checkStopOrders();

public:
    explicit OrderBook(const std::string& allocation);

    void addOrder(Order order);
    void removeOrder(const Order& order);
    void matchOrders();
    int  getQuantity(const Order& order);
    double getLowestAskPrice() const;
    double getHighestBidPrice() const;
    void dispBids();
    void dispAsks();
    const std::map<double, std::deque<Order>>& getBids() const { return bids; }
    const std::map<double, std::deque<Order>>& getAsks() const { return asks; }
};

#endif

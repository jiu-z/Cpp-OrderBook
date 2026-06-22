#include "orderbook.h"

OrderBook::OrderBook(const std::string& allocation) : allocation(allocation) {}

void OrderBook::addOrder(Order order) {
    if (order.orderType == Order::STOP) {
        stopOrders.push_back(order);
    }
    // Market orders immediately take the best available price
    if (order.type == Order::BUY && order.orderType == Order::MARKET) {
        order.price = !asks.empty() ? asks.begin()->first : std::numeric_limits<double>::max();
    } else if (order.type == Order::SELL && order.orderType == Order::MARKET) {
        order.price = !bids.empty() ? bids.rbegin()->first : std::numeric_limits<double>::lowest();
    }

    if (order.type == Order::BUY) {
        bids[order.price].push_back(order);
    } else {
        asks[order.price].push_back(order);
    }

    checkStopOrders();
    matchOrders();
}

void OrderBook::removeOrder(const Order& order) {
    auto& book = (order.type == Order::BUY) ? bids : asks;
    auto it = book.find(order.price);
    if (it != book.end()) {
        auto& orders = it->second;
        orders.erase(std::remove(orders.begin(), orders.end(), order), orders.end());
        if (orders.empty()) book.erase(it);
    }
}

// Promote stop orders that have been triggered
void OrderBook::checkStopOrders() {
    for (auto it = stopOrders.begin(); it != stopOrders.end();) {
        bool triggered = (it->type == Order::BUY  && it->stopPrice <= getLowestAskPrice()) ||
                         (it->type == Order::SELL && it->stopPrice >= getHighestBidPrice());
        if (triggered) {
            it->orderType = Order::MARKET;
            addOrder(*it);
            it = stopOrders.erase(it);
        } else {
            ++it;
        }
    }
}

void OrderBook::matchOrders() {
    while (!bids.empty() && !asks.empty()) {
        auto highestBid = bids.rbegin();
        auto lowestAsk  = asks.begin();

        if (highestBid->first < lowestAsk->first) break;  // No crossing

        if (allocation == "PRORATA") {
            matchOrdersProRata(highestBid->second, lowestAsk->second);
        } else {
            matchOrdersFIFO(highestBid->second, lowestAsk->second);
        }

        if (highestBid->second.empty()) bids.erase(highestBid->first);
        if (lowestAsk->second.empty())  asks.erase(lowestAsk->first);
    }
}

// FIFO: match oldest bid against oldest ask at each price level
void OrderBook::matchOrdersFIFO(std::deque<Order>& bidOrders, std::deque<Order>& askOrders) {
    while (!bidOrders.empty() && !askOrders.empty()) {
        Order& bid = bidOrders.front();
        Order& ask = askOrders.front();
        int qty = std::min(bid.quantity, ask.quantity);
        executeTrade(bid, ask, qty);
        bid.quantity -= qty;
        ask.quantity -= qty;
        if (bid.quantity == 0) bidOrders.pop_front();
        if (ask.quantity == 0) askOrders.pop_front();
    }
}

// Pro-rata: allocate ask quantity proportionally across all bids at this level
void OrderBook::matchOrdersProRata(std::deque<Order>& bidOrders, std::deque<Order>& askOrders) {
    int totalBid = 0;
    for (const auto& b : bidOrders) totalBid += b.quantity;

    for (auto& bid : bidOrders) {
        if (askOrders.empty()) break;
        double ratio    = static_cast<double>(bid.quantity) / totalBid;
        int    alloc    = static_cast<int>(ratio * askOrders.front().quantity);
        if (alloc == 0) continue;
        executeTrade(bid, askOrders.front(), alloc);
        bid.quantity                -= alloc;
        askOrders.front().quantity  -= alloc;
        if (askOrders.front().quantity == 0) askOrders.pop_front();
    }
    bidOrders.erase(std::remove_if(bidOrders.begin(), bidOrders.end(),
                                   [](const Order& o) { return o.quantity == 0; }),
                    bidOrders.end());
}

void OrderBook::executeTrade(Order& bid, Order& ask, int qty) {
    double tradePrice = ask.price;
    std::cout << "Trade: " << qty << " @ " << tradePrice
              << " [bid#" << bid.orderId << " vs ask#" << ask.orderId << "]\n";
}

double OrderBook::getLowestAskPrice() const {
    return asks.empty() ? std::numeric_limits<double>::max() : asks.begin()->first;
}

double OrderBook::getHighestBidPrice() const {
    return bids.empty() ? 0.0 : bids.rbegin()->first;
}

void OrderBook::dispBids() {
    std::cout << "=== BIDS ===\n";
    for (auto it = bids.rbegin(); it != bids.rend(); ++it) {
        std::cout << "  Price: " << it->first << " | Orders: " << it->second.size() << "\n";
    }
}

void OrderBook::dispAsks() {
    std::cout << "=== ASKS ===\n";
    for (auto& [price, orders] : asks) {
        std::cout << "  Price: " << price << " | Orders: " << orders.size() << "\n";
    }
}

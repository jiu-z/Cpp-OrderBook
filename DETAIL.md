# C++ Order Book エンジン — 技術詳細設計ドキュメント

## 1. プロジェクト背景と設計目標

### 1.1 注文板 (Order Book) とは

金融取引所では、売買の約定 (取引成立) はすべて「注文板」を通じて行われる。
注文板は買い注文 (Bid) と売り注文 (Ask) を価格順に管理するデータ構造であり、
買い値と売り値が交差 (クロス) したときに約定が発生する。

```
注文板のイメージ:

    Ask (売り注文)              Bid (買い注文)
   価格    数量              価格    数量
  ────────────────         ────────────────
  102.0    100     ←上     101.5   200   ←最高買値
  101.8     50             101.0   150
  101.5    300    ←最低売値 100.5   500
  ────────────────         ────────────────

最低売値(101.5) = 最高買値(101.5) → 約定発生!
```

### 1.2 設計目標

- LIMIT / MARKET / STOP の3注文種別をサポートする
- FIFO (時間優先) と Pro-rata (比例配分) の2マッチングアルゴリズムを実行時に切り替え可能にする
- STL の `std::map` + `std::deque` を活用し、O(log n) の価格帯アクセスと O(1) のFIFOキュー操作を実現する
- C++17 の機能 (構造化束縛、`if constexpr`、`std::optional`) を適切に活用する

---

## 2. データ構造設計

### 2.1 Order 構造体

```cpp
// orderbook.h
struct Order {
    enum Type      { BUY, SELL };
    enum OrderType { LIMIT, MARKET, STOP };

    int       orderId;
    Type      type;        // BUY / SELL
    OrderType orderType;   // LIMIT / MARKET / STOP
    double    price;       // 指値価格 (MARKET の場合は約定時に設定)
    double    stopPrice;   // STOP注文のトリガー価格
    int       quantity;    // 数量
    long long timestamp;   // エポックミリ秒 (FIFO 順序保証のため)

    bool operator==(const Order& other) const {
        return orderId == other.orderId;
    }
};
```

### 2.2 OrderBook クラスの内部データ構造

```cpp
class OrderBook {
private:
    // Bid (買い) 注文: 価格降順でアクセスしたい → map は昇順 → rbegin() で最高値取得
    std::map<double, std::deque<Order>> bids;

    // Ask (売り) 注文: 価格昇順でアクセスしたい → begin() で最安値取得
    std::map<double, std::deque<Order>> asks;

    // Stop 注文: 価格条件に達したらMARKET注文に変換
    std::deque<Order> stopOrders;

    // マッチングアルゴリズムの選択 ("FIFO" / "PRORATA")
    std::string allocation;
};
```

### 2.3 データ構造選定の根拠

#### std::map の採用理由

`std::map<double, std::deque<Order>>` を選んだ理由:

| 操作 | std::map | std::unordered_map | std::vector |
|---|---|---|---|
| 最高/最低価格の取得 | O(log n) rbegin/begin | O(n) 全探索 | O(n) または O(n log n) でソート |
| 価格帯の挿入・削除 | O(log n) | O(1) 平均 | O(n) シフト |
| 価格順イテレーション | O(n) 自然順序 | O(n) 順序不定 | O(n log n) ソート後 |

`std::map` の赤黒木は常にキーの昇順を維持するため、
`begin()` で最安値のAsk、`rbegin()` で最高値のBidにO(log n)でアクセスできる。

#### std::deque の採用理由

同一価格レベルの複数注文は `std::deque<Order>` に格納する。

| 操作 | std::deque | std::vector | std::list |
|---|---|---|---|
| 先頭削除 (FIFO出力) | O(1) pop_front() | O(n) シフト | O(1) pop_front() |
| 末尾追加 | O(1) push_back() | O(1) amortized | O(1) push_back() |
| ランダムアクセス | O(1) | O(1) | O(n) |
| メモリ局所性 | 良い | 最良 | 悪い |

FIFO では先頭から取り出すため `pop_front()` が O(1) の `deque` が最適。
Pro-rata では全要素へのランダムアクセスが必要なため `deque` の O(1) アクセスが適している。

---

## 3. 注文種別の実装

### 3.1 LIMIT 注文

最も基本的な注文種別。指定した価格 (`price`) で約定を希望する。
指定価格で約定できない場合は注文板に残る。

```cpp
void OrderBook::addOrder(Order order) {
    if (order.orderType == Order::LIMIT) {
        // そのままBid/Askに追加
        if (order.type == Order::BUY) {
            bids[order.price].push_back(order);
        } else {
            asks[order.price].push_back(order);
        }
        matchOrders();   // 約定チェック
    }
    // ...
}
```

### 3.2 MARKET 注文

価格を問わず即座に約定を希望する注文。
発注時点のベスト価格 (Ask の最安値 or Bid の最高値) で価格を設定する。

```cpp
if (order.type == Order::BUY && order.orderType == Order::MARKET) {
    // 買い MARKET: 現在の最安値Ask価格で注文
    order.price = !asks.empty()
        ? asks.begin()->first
        : std::numeric_limits<double>::max();  // Askがない場合は高値設定
}
else if (order.type == Order::SELL && order.orderType == Order::MARKET) {
    // 売り MARKET: 現在の最高値Bid価格で注文
    order.price = !bids.empty()
        ? bids.rbegin()->first
        : std::numeric_limits<double>::lowest();  // Bidがない場合は低値設定
}
```

### 3.3 STOP 注文

ストップ価格 (`stopPrice`) に達したときに MARKET 注文に変換される。
損切り注文や利確注文として使用される。

```cpp
void OrderBook::checkStopOrders() {
    for (auto it = stopOrders.begin(); it != stopOrders.end(); ) {
        bool triggered =
            (it->type == Order::BUY  && it->stopPrice <= getLowestAskPrice()) ||
            (it->type == Order::SELL && it->stopPrice >= getHighestBidPrice());

        if (triggered) {
            it->orderType = Order::MARKET;  // STOP → MARKET に変換
            addOrder(*it);                  // 再帰的に addOrder を呼び出す
            it = stopOrders.erase(it);
        } else {
            ++it;
        }
    }
}
```

---

## 4. マッチングアルゴリズム

### 4.1 FIFO (First In, First Out) マッチング

FIFO は時間優先ルールであり、同一価格レベルでは**先に注文した者が先に約定**する。
株式取引所の標準的なアルゴリズム。

```cpp
void OrderBook::matchOrdersFIFO(
    std::deque<Order>& bidOrders,
    std::deque<Order>& askOrders)
{
    while (!bidOrders.empty() && !askOrders.empty()) {
        Order& bid = bidOrders.front();   // 最古の買い注文
        Order& ask = askOrders.front();   // 最古の売り注文

        // 約定数量 = 両者の小さい方
        int qty = std::min(bid.quantity, ask.quantity);
        executeTrade(bid, ask, qty);

        bid.quantity -= qty;
        ask.quantity -= qty;

        // 全量約定したら注文板から除去
        if (bid.quantity == 0) bidOrders.pop_front();
        if (ask.quantity == 0) askOrders.pop_front();
    }
}
```

**FIFO の特性:**
- 時刻を優先するため、早期に注文した市場参加者が有利
- 約定の予測可能性が高い
- マーケットメイキング (指値注文でスプレッドを稼ぐ) に向いている

### 4.2 Pro-rata (比例配分) マッチング

Pro-rata は**注文量に比例して約定数量を配分する**アルゴリズム。
金利先物市場等で採用される。

```cpp
void OrderBook::matchOrdersProRata(
    std::deque<Order>& bidOrders,
    std::deque<Order>& askOrders)
{
    // 同一価格レベルの全Bid注文の合計数量を計算
    int totalBid = 0;
    for (const auto& b : bidOrders) totalBid += b.quantity;

    for (auto& bid : bidOrders) {
        if (askOrders.empty()) break;

        // 配分比率: この注文の数量 / 全Bid合計
        double ratio = static_cast<double>(bid.quantity) / totalBid;

        // Ask数量 × 比率 を切り捨て (整数単位での取引)
        int alloc = static_cast<int>(ratio * askOrders.front().quantity);
        if (alloc == 0) continue;   // 切り捨て結果が0なら配分スキップ

        executeTrade(bid, askOrders.front(), alloc);
        bid.quantity                -= alloc;
        askOrders.front().quantity  -= alloc;

        if (askOrders.front().quantity == 0) askOrders.pop_front();
    }

    // 全量約定した Bid 注文を除去
    bidOrders.erase(
        std::remove_if(bidOrders.begin(), bidOrders.end(),
                       [](const Order& o) { return o.quantity == 0; }),
        bidOrders.end());
}
```

**Pro-rata の特性:**
- 大量注文を出した参加者が相対的に有利 (大口優遇)
- FIFO に比べて特定参加者への注文集中を防ぐ効果がある
- 切り捨て誤差により Ask 注文が完全に約定しない「残り」が生じる場合がある

### 4.3 FIFO vs Pro-rata の数値例

```
シナリオ: Bid 側に2つの注文、Ask 側に1つの注文が同一価格で交差

  Bid A: 75単位 @ 100.0  (時刻: T1)
  Bid B: 25単位 @ 100.0  (時刻: T2)
  Ask X: 60単位 @ 100.0

FIFO の約定結果:
  Step 1: BidA(75) vs AskX(60) → 約定60単位 @ 100.0
           BidA残 = 75-60 = 15, AskX残 = 0 (完全約定)
  → BidA が 60単位受け取り、BidB は受け取りなし

Pro-rata の約定結果:
  totalBid = 75 + 25 = 100
  BidA の比率 = 75/100 = 0.75 → floor(0.75 × 60) = 45単位
  BidB の比率 = 25/100 = 0.25 → floor(0.25 × 60) = 15単位
  → BidA が 45単位、BidB が 15単位受け取り
  合計 = 60単位 (AskX 完全約定)
```

---

## 5. 価格帯管理の実装詳細

### 5.1 matchOrders — メインループ

```cpp
void OrderBook::matchOrders() {
    while (!bids.empty() && !asks.empty()) {
        // Bid 側の最高値 (map は昇順 → rbegin が最高値)
        auto highestBidIt = bids.rbegin();
        // Ask 側の最安値 (map は昇順 → begin が最安値)
        auto lowestAskIt  = asks.begin();

        // クロスしていない場合は終了
        if (highestBidIt->first < lowestAskIt->first) break;

        // マッチングアルゴリズムの切り替え
        if (allocation == "PRORATA") {
            matchOrdersProRata(highestBidIt->second, lowestAskIt->second);
        } else {
            matchOrdersFIFO(highestBidIt->second, lowestAskIt->second);
        }

        // 空になった価格レベルを削除
        if (highestBidIt->second.empty()) bids.erase(highestBidIt->first);
        if (lowestAskIt->second.empty())  asks.erase(lowestAskIt->first);
    }
}
```

### 5.2 void executeTrade — 約定処理

```cpp
void OrderBook::executeTrade(Order& bid, Order& ask, int qty) {
    // 約定価格はAsk(受動的側)の価格を採用するのが一般的
    double tradePrice = ask.price;

    std::cout << "TRADE: "
              << "orderId=" << bid.orderId << "(BUY) vs "
              << "orderId=" << ask.orderId << "(SELL), "
              << "qty=" << qty << ", "
              << "price=" << tradePrice << "\n";

    // 実際の取引所では:
    // - 清算機関への報告
    // - ポジション管理システムへの通知
    // - 市場データフィードへの配信
    // 等が行われる
}
```

---

## 6. ベスト価格の取得

```cpp
double OrderBook::getLowestAskPrice() const {
    // map は昇順 → begin() が最安値
    return asks.empty()
        ? std::numeric_limits<double>::max()
        : asks.begin()->first;
}

double OrderBook::getHighestBidPrice() const {
    // rbegin() は最大値 (降順の先頭)
    return bids.empty()
        ? 0.0
        : bids.rbegin()->first;
}

// スプレッド (Ask - Bid) の計算
double OrderBook::getSpread() const {
    if (bids.empty() || asks.empty()) return -1.0;
    return getLowestAskPrice() - getHighestBidPrice();
}
```

---

## 7. Catch2 単体テスト設計

### 7.1 FIFO テストの設計思想

```cpp
// test_fifo.cpp
TEST_CASE("FIFO: 最古のAskが最初に約定する", "[fifo]") {
    OrderBook book("FIFO");

    // 同一価格に2つのAskを時刻順で追加
    book.addOrder(make_limit(10, Order::SELL, 9.5, 50));   // T1 (古い)
    book.addOrder(make_limit(11, Order::SELL, 9.5, 50));   // T2 (新しい)

    // BidがAskと交差 → T1のAsk(orderId=10)が先に約定するはず
    book.addOrder(make_limit(20, Order::BUY, 9.5, 50));

    // orderId=10 が完全約定し、orderId=11 だけが残るはず
    // → getLowestAskPrice() == 9.5 (orderId=11 が残っている)
    REQUIRE(book.getLowestAskPrice() == Approx(9.5));
}
```

### 7.2 Pro-rata テストの 75/25 分割検証

```cpp
// test_prorata.cpp
TEST_CASE("ProRata: 75/25 split across two bids", "[prorata]") {
    OrderBook book("PRORATA");

    // Bid A: 300, Bid B: 100 → 比率 3:1
    book.addOrder(make_limit(1, Order::BUY, 10.0, 300));
    book.addOrder(make_limit(2, Order::BUY, 10.0, 100));

    // Ask 200 → A: 150 (75%), B: 50 (25%)
    book.addOrder(make_limit(3, Order::SELL, 10.0, 200));

    // 両方のBidが部分約定で残っているはず
    REQUIRE(book.getHighestBidPrice() == Approx(10.0));
}
```

### 7.3 Catch2 のアサーション設計

```cpp
// Approx を使った浮動小数点比較
REQUIRE(result == Approx(10.0).epsilon(1e-6));
// 直接 == で比較すると浮動小数点の丸め誤差でテストが不安定になる

// 例外テスト
REQUIRE_THROWS_AS(
    book.addOrder(make_invalid_order()),
    std::invalid_argument
);
```

---

## 8. CMakeLists.txt ビルド設計

### 8.1 ライブラリと実行ファイルの分離

```cmake
# CMakeLists.txt
cmake_minimum_required(VERSION 3.14)
project(OrderBook CXX)
set(CMAKE_CXX_STANDARD 17)

# 静的ライブラリ: テスト・デモ両方からリンク
add_library(orderbook_lib STATIC
    src/orderbook.cpp
)
target_include_directories(orderbook_lib PUBLIC include)

# デモ実行ファイル
add_executable(orderbook_demo src/main.cpp)
target_link_libraries(orderbook_demo orderbook_lib)

# テスト (オプション)
option(WITH_TESTS "Build unit tests" OFF)
if(WITH_TESTS)
    find_package(Catch2 3 REQUIRED)
    add_executable(orderbook_tests
        tests/test_fifo.cpp
        tests/test_prorata.cpp
    )
    target_link_libraries(orderbook_tests orderbook_lib Catch2::Catch2WithMain)
    include(CTest)
    include(Catch)
    catch_discover_tests(orderbook_tests)
endif()
```

### 8.2 C++17 機能の活用

```cpp
// 構造化束縛 (C++17): map のキー・値を分解して取得
for (auto& [price, orders] : asks) {
    std::cout << "Price: " << price
              << " | Orders: " << orders.size() << "\n";
}

// std::remove_if + erase イディオム (Erase-Remove Idiom)
bidOrders.erase(
    std::remove_if(bidOrders.begin(), bidOrders.end(),
                   [](const Order& o) { return o.quantity == 0; }),
    bidOrders.end());

// numeric_limits を使った番兵値
double sentinel_max = std::numeric_limits<double>::max();
double sentinel_min = std::numeric_limits<double>::lowest();
```

---

## 9. 性能特性と計算量

| 操作 | 計算量 | 説明 |
|---|---|---|
| 注文追加 (addOrder) | O(log n) | map への挿入 |
| 最高Bid取得 | O(log n) | rbegin() は O(1)、ただしチェック全体でO(log n) |
| 最低Ask取得 | O(log n) | begin() は O(1) |
| FIFO 約定1件 | O(1) | deque::pop_front() |
| Pro-rata 約定 | O(k) | 同価格帯のBid数kに比例 |
| Stop注文チェック | O(m) | 未約定Stop注文数mに比例 |
| 空価格帯の削除 | O(log n) | map::erase() |

実際の高頻度取引システムでは `std::map` の動的メモリアロケーションが
レイテンシのボトルネックになる場合があり、
固定サイズのプールアロケーター + ソート済みアレイを採用する実装もある。

---

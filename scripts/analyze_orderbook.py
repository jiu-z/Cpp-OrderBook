"""
OrderBook シミュレーション & 分析スクリプト (Python)

C++ OrderBook エンジンが生成した取引ログ (CSV) を読み込み、
以下の分析を行う:
  1. 約定ログのパース
  2. 価格帯ごとの出来高集計
  3. FIFO vs Pro-rata の配分比較
  4. スプレッド推移の可視化

実行方法:
  python analyze_orderbook.py trades.csv
  python analyze_orderbook.py --simulate   # サンプルデータでシミュレーション
"""

import sys
import csv
import math
from collections import defaultdict
from dataclasses import dataclass, field
from typing import List, Dict, Tuple


# ────────────────────────────────────────
# データクラス
# ────────────────────────────────────────

@dataclass
class Trade:
    trade_id:   int
    bid_id:     int
    ask_id:     int
    price:      float
    quantity:   int
    algorithm:  str   # "FIFO" or "PRORATA"


@dataclass
class PriceLevel:
    price:    float
    volume:   int = 0
    count:    int = 0


# ────────────────────────────────────────
# CSV パーサー
# ────────────────────────────────────────

def parse_trades(filepath: str) -> List[Trade]:
    """
    C++ エンジンが出力する trade ログの形式:
      trade_id,bid_id,ask_id,price,quantity,algorithm
    """
    trades = []
    with open(filepath, newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            trades.append(Trade(
                trade_id  = int(row["trade_id"]),
                bid_id    = int(row["bid_id"]),
                ask_id    = int(row["ask_id"]),
                price     = float(row["price"]),
                quantity  = int(row["quantity"]),
                algorithm = row["algorithm"],
            ))
    return trades


# ────────────────────────────────────────
# 分析関数
# ────────────────────────────────────────

def aggregate_by_price(trades: List[Trade]) -> Dict[float, PriceLevel]:
    """価格帯ごとの出来高を集計する"""
    levels: Dict[float, PriceLevel] = {}
    for t in trades:
        # 浮動小数点の丸め誤差を避けるため round() でキー正規化
        key = round(t.price, 6)
        if key not in levels:
            levels[key] = PriceLevel(price=key)
        levels[key].volume += t.quantity
        levels[key].count  += 1
    return dict(sorted(levels.items()))


def compare_algorithms(trades: List[Trade]) -> Dict[str, dict]:
    """FIFO と PRORATA の統計を比較する"""
    stats = defaultdict(lambda: {"total_volume": 0, "trade_count": 0, "prices": []})
    for t in trades:
        s = stats[t.algorithm]
        s["total_volume"] += t.quantity
        s["trade_count"]  += 1
        s["prices"].append(t.price)

    result = {}
    for algo, s in stats.items():
        prices = s["prices"]
        result[algo] = {
            "total_volume": s["total_volume"],
            "trade_count":  s["trade_count"],
            "avg_price":    sum(prices) / len(prices) if prices else 0.0,
            "min_price":    min(prices) if prices else 0.0,
            "max_price":    max(prices) if prices else 0.0,
        }
    return result


def compute_vwap(trades: List[Trade]) -> float:
    """Volume Weighted Average Price (VWAP) を計算する"""
    total_pv = sum(t.price * t.quantity for t in trades)
    total_v  = sum(t.quantity for t in trades)
    return total_pv / total_v if total_v > 0 else 0.0


# ────────────────────────────────────────
# シミュレーション (--simulate フラグ時)
# ────────────────────────────────────────

def simulate_trades() -> List[Trade]:
    """サンプル取引データを生成してアルゴリズム比較を可視化"""
    trades = [
        # FIFO: 時刻優先 → 古い注文が優先的に約定
        Trade(1,  10, 20, 100.0, 75, "FIFO"),   # Bid A (75) が全量 Ask と約定
        Trade(2,  11, 21,  99.5, 30, "FIFO"),
        Trade(3,  12, 22, 101.0, 50, "FIFO"),

        # PRORATA: 比例配分 → 注文量に応じて分配
        Trade(4, 100, 200, 100.0, 45, "PRORATA"),  # Bid A (300) が 75% = 45 受け取り
        Trade(5, 101, 200, 100.0, 15, "PRORATA"),  # Bid B (100) が 25% = 15 受け取り
        Trade(6, 102, 201,  99.8, 60, "PRORATA"),
    ]
    return trades


# ────────────────────────────────────────
# レポート出力
# ────────────────────────────────────────

def print_report(trades: List[Trade]) -> None:
    print("=" * 60)
    print("  OrderBook 分析レポート")
    print("=" * 60)

    print(f"\n総約定件数  : {len(trades)}")
    print(f"総出来高    : {sum(t.quantity for t in trades)}")
    print(f"VWAP        : {compute_vwap(trades):.4f}")

    print("\n── 価格帯別出来高 ──")
    for price, level in aggregate_by_price(trades).items():
        bar = "█" * (level.volume // 5)
        print(f"  {price:8.2f}  vol={level.volume:5d}  cnt={level.count:3d}  {bar}")

    print("\n── アルゴリズム比較 ──")
    for algo, stats in compare_algorithms(trades).items():
        print(f"  [{algo}]")
        print(f"    総出来高 : {stats['total_volume']}")
        print(f"    約定件数 : {stats['trade_count']}")
        print(f"    平均価格 : {stats['avg_price']:.4f}")
        print(f"    価格範囲 : {stats['min_price']:.2f} ～ {stats['max_price']:.2f}")

    print("\n" + "=" * 60)


# ────────────────────────────────────────
# エントリポイント
# ────────────────────────────────────────

def main() -> None:
    if len(sys.argv) < 2 or sys.argv[1] == "--simulate":
        print("[INFO] シミュレーションモードで実行します")
        trades = simulate_trades()
    else:
        filepath = sys.argv[1]
        print(f"[INFO] ファイル読み込み: {filepath}")
        trades = parse_trades(filepath)

    print_report(trades)


if __name__ == "__main__":
    main()

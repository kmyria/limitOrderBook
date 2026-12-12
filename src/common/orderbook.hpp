// orderbook.hpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>
#include <map>
#include <new>
#include <vector>

enum class Side : std::uint8_t { Buy = 0, Sell = 1 };
enum class OrderType : std::uint8_t { Limit = 0, Market = 1, IOC = 2, FOK = 3 };

using Id = uint64_t;
using Timestamp = uint64_t;
using Price = uint64_t;
using Qty = uint32_t;

// Each price level contains a doubly linked list of Orders
// O(n) Insertion, O(n) deletion, O(1) get best/worst price

// Map of price levels

struct alignas(std::hardware_constructive_interference_size) Order {
        Id id;
        Timestamp timestamp;
        Price price;
        Qty initial_qty;
        Qty remaining_qty;

        // Implement intrusive after testing deque first
        // Order* prev;
        // Order* next;
        // Order* price_level; // TODO: fix type later

        Side side;
        OrderType order_type;

        bool operator==(const Order&) const = default;
};

using PriceLevel = std::deque<Order>;
using Book = std::map<uint32_t, PriceLevel>;

using Logging = std::vector<Order>;
struct alignas(std::hardware_constructive_interference_size) Log {
        const Logging& logs_;
        const Book& asks_;
        const Book& bids_;
};

struct Empty { };

static_assert(sizeof(Order) <= 64, "Order struct exceeds 64 bytes!");

template <bool EnableLogging = false>
class OrderBook {
    public:
        OrderBook() = default;
        void add_order(Order& order);
        void cancel_order(Id& id);
        Log status()
                requires(EnableLogging);

    private:
        template <Side side>
        void match_order(Order& order);
        template <Side side>
        void add_order_to_book(Order& order);

        Book asks_;
        Book bids_;
        [[no_unique_address]] std::conditional_t<EnableLogging, Logging, Empty> logs_;

        uint32_t order_id = 0;
};

template <bool EnableLogging>
void OrderBook<EnableLogging>::add_order(Order& order)
{
        if (order.side == Side::Buy) {
                match_order<Side::Buy>(order);
                add_order_to_book<Side::Buy>(order);
        } else {
                match_order<Side::Sell>(order);
                add_order_to_book<Side::Sell>(order);
        }
}

template <bool EnableLogging>
Log OrderBook<EnableLogging>::status()
        requires(EnableLogging)
{
        return Log { logs_, asks_, bids_ };
}

template <bool EnableLogging>
template <Side side>
void OrderBook<EnableLogging>::match_order(Order& order)
{
        Qty& quantity = order.remaining_qty;
        const Price& order_price = order.price;

        Book& book = [&]() -> auto& {
                if constexpr (side == Side::Buy) {
                        return asks_;
                } else {
                        return bids_;
                }
        }();

        while (quantity > 0 && !book.empty()) {
                auto& [price, price_level] = [&]() -> auto& {
                        if constexpr (side == Side::Buy) {
                                return *asks_.begin();
                        } else {
                                return *bids_.rbegin();
                        }
                }();

                if constexpr (side == Side::Buy) {
                        if (order_price < price)
                                break;
                } else {
                        if (order_price > price)
                                break;
                }

                while (quantity > 0 && !price_level.empty()) {
                        Order& best = price_level.front();
                        Qty trade_quantity = std::min(best.remaining_qty, quantity);
                        best.remaining_qty -= trade_quantity;
                        quantity -= trade_quantity;

                        if constexpr (EnableLogging) {
                                // Don't remove until new format; using remaining_qty as fills
                                logs_.emplace_back(Order {
                                    .id = order.id,
                                    .timestamp = order.timestamp,
                                    .price = order.price,
                                    .initial_qty = order.initial_qty,
                                    .remaining_qty = trade_quantity,
                                    .side = order.side,
                                    .order_type = order.order_type,
                                });
                        }

                        if (best.remaining_qty == 0) {
                                price_level.pop_front();
                        } else {
                                break;
                        }
                }

                if (price_level.empty()) {
                        book.erase(price);
                }
        }
}

template <bool EnableLogging>
template <Side side>
void OrderBook<EnableLogging>::add_order_to_book(Order& order)
{
        if (order.remaining_qty == 0)
                return;

        const Price& price = order.price;
        if constexpr (side == Side::Buy) {
                bids_[price].push_back(order);
        } else {
                asks_[price].push_back(order);
        }

        if constexpr (EnableLogging) {
                logs_.push_back(order);
        }

}

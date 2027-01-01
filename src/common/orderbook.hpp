// orderbook.hpp
#pragma once

#include <algorithm>
#include <cstdint>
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
        Order() noexcept = default;
        Order(Id        id,
              Timestamp timestamp,
              Price     price,
              Qty       initial_qty,
              Qty       remaining_qty,
              Order*    prev,
              Order*    next,
              void*     price_level,
              Side      side,
              OrderType order_type)
            : id(id)
            , timestamp(timestamp)
            , price(price)
            , initial_qty(initial_qty)
            , remaining_qty(remaining_qty)
            , prev(prev)
            , next(next)
            , price_level(price_level)
            , side(side)
            , order_type(order_type) { };

        bool operator==(const Order&) const = default;

        Id        id;
        Timestamp timestamp;
        Price     price;
        Qty       initial_qty;
        Qty       remaining_qty;
        Order*    prev {nullptr};
        Order*    next {nullptr};
        void*     price_level;
        Side      side;
        OrderType order_type;
};

struct alignas(std::hardware_constructive_interference_size) PriceLevel {
        Price    price;
        uint64_t total_vol;
        Qty      order_count;
        Order*   head {nullptr};
        Order*   tail {nullptr};
};

using Book = std::map<Price, PriceLevel>;

using Logging = std::vector<Order>;
struct alignas(std::hardware_constructive_interference_size) Log {
        const Logging& logs_;
        const Book&    asks_;
        const Book&    bids_;
};

struct Empty { };

static_assert(sizeof(Order) <= 64, "Order struct exceeds 64 bytes!");

template <bool EnableLogging = false>
class OrderBook {
public:
        OrderBook() = default;
        void add_order(Order& order);
        void cancel_order(Id& id);
        Log  status()
                requires(EnableLogging);

private:
        template <Side side>
        void match_order(Order& order);
        template <Side side>
        void add_order_to_book(Order& order);

        Book                                                                    asks_;
        Book                                                                    bids_;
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
        return Log {logs_, asks_, bids_};
}

template <bool EnableLogging>
template <Side side>
void OrderBook<EnableLogging>::match_order(Order& order)
{
        Qty&         quantity = order.remaining_qty;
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

                while (quantity > 0 && price_level.order_count) {
                        Order& best = *price_level.head;
                        Qty    trade_quantity = std::min(best.remaining_qty, quantity);
                        best.remaining_qty -= trade_quantity;
                        quantity -= trade_quantity;

                        if constexpr (EnableLogging) {
                                // Don't remove until new format; using remaining_qty as fills
                                logs_.emplace_back(Order {
                                        order.id,
                                        order.timestamp,
                                        order.price,
                                        order.initial_qty,
                                        trade_quantity,
                                        nullptr,
                                        nullptr,
                                        nullptr,
                                        order.side,
                                        order.order_type,
                                });
                        }

                        price_level.total_vol -= trade_quantity;
                        if (best.remaining_qty == 0) {
                                price_level.head = price_level.head->next;
                                if (price_level.head) {
                                        price_level.head->prev = nullptr;
                                } else {
                                        price_level.tail = nullptr;
                                }
                                --price_level.order_count;
                        } else {
                                break;
                        }
                }

                if (!price_level.order_count) {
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

        Book& book = [&]() -> auto& {
                if constexpr (side == Side::Sell) {
                        return asks_;
                } else {
                        return bids_;
                }
        }();

        auto [it, inserted] = book.try_emplace(price,
                                               PriceLevel {
                                                       .price = price,
                                                       .total_vol = order.remaining_qty,
                                                       .order_count = 1,
                                                       .head = &order,
                                                       .tail = &order,
                                               });

        if (inserted) [[unlikely]] {
                order.prev = nullptr;
        } else {
                auto& price_level = it->second;
                price_level.total_vol += order.remaining_qty;
                ++price_level.order_count;

                order.prev = price_level.tail;
                price_level.tail->next = &order;
                price_level.tail = &order;
        }

        if constexpr (EnableLogging) {
                logs_.push_back(order);
        }
}

// orderbook.hpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <deque>
#include <map>
#include <new>

enum class Side : std::uint8_t { Buy = 0, Sell = 1};
enum class OrderType : std::uint8_t { Limit = 0, Market = 1, IOC = 2, FOK = 3};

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
};

static_assert(sizeof(Order) <= 64, "Order struct exceeds 64 bytes!");

template <bool EnableTest = false>
class OrderBook {
public:
        OrderBook() = default;
        void add_order(Order& order);

        void cancel_order(Id id); 

        void status() requires (EnableTest);

private:
        using PriceLevel = std::deque<Order>;
        using Book = std::map<uint32_t, PriceLevel>;

        template<Side side>
        void match_order(Order& order);

        template <Side side>
        void add_order_to_book(Order& order);

        Book asks_;
        Book bids_;

        uint32_t order_id = 0;
};

template <bool EnableTest>
void OrderBook<EnableTest>::add_order(Order& order)
{
        if (order.side == Side::Buy) {
                match_order<Side::Buy>(order);
                add_order_to_book<Side::Buy>(order);
        } else {
                match_order<Side::Sell>(order);
                add_order_to_book<Side::Sell>(order);
        }
}

template <bool EnableTest>
void OrderBook<EnableTest>::status() requires (EnableTest)
{
        // TODO: consider static vs non static here
        // not priority
        constexpr int limit = 10;
        std::cout << "asks_\n";
        int shown = 0;
        for (auto it = asks_.begin(); it != asks_.end() && shown < limit; ++it) {
                for (const Order& order : it->second) {
                        if (shown++ >= limit)
                                break;
                        std::cout << "{" << order.price << " " << order.remaining_qty << "}\n";
                }
        }

        std::cout << "bids_\n";
        shown = 0;
        for (auto it = bids_.rbegin(); it != bids_.rend() && shown < limit; ++it) {
                for (const Order& order : it->second) {
                        if (shown++ >= limit)
                                break;
                        std::cout << "{" << order.price << " " << order.remaining_qty << "}\n";
                }
        }
}

template <bool EnableTest>
template <Side side>
void OrderBook<EnableTest>::match_order(Order& order)
{
        Qty& quantity = order.remaining_qty;
        const Price& order_price = order.price;

        const Book& book = [&]() -> auto& {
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
                        uint32_t trade_quantity = std::min(best.remaining_qty, quantity);
                        best.remaining_qty -= trade_quantity;
                        quantity -= trade_quantity;

                        if constexpr (EnableTest) {
                                std::cout << trade_quantity << " units at " << best.price
                                          << " filled\n";
                        }

                        if (best.remaining_qty== 0) {
                                price_level.pop_front();
                        } else {
                                break;
                        }
                }

                if constexpr (side == Side::Buy) {
                        if (price_level.empty()) {
                                asks_.erase(price);
                        }
                } else {
                        if (price_level.empty()) {
                                bids_.erase(price);
                        }
                }
        }
}

template <bool EnableTest>
template <Side side>
void OrderBook<EnableTest>::add_order_to_book(Order& order)
{
        if (order.remaining_qty == 0)
                return;

        Price& price = order.price;
        if constexpr (side == Side::Buy) {
                bids_[price].push_back(order);
        } else {
                asks_[price].push_back(order);
        }
}

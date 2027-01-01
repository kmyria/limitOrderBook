#include "common/orderbook.hpp"
#include <gtest/gtest.h>

class OrderBookFixture : public ::testing::Test {
protected:
        void SetUp() override { }

        void TearDown() override { }

        OrderBook<true> order_book;
};

Order valid_sell_order_1 = Order {
        1,
        1,
        10,
        10,
        10,
        nullptr,
        nullptr,
        nullptr,
        Side::Sell,
        OrderType::Limit,
};

Order valid_sell_order_2 = Order {
        1,
        1,
        11,
        10,
        10,
        nullptr,
        nullptr,
        nullptr,
        Side::Sell,
        OrderType::Limit,
};

Order valid_buy_order_1 = Order {
        1,
        1,
        10,
        5,
        5,
        nullptr,
        nullptr,
        nullptr,
        Side::Buy,
        OrderType::Limit,
};

Order valid_buy_order_2 = Order {
        1,
        1,
        9,
        10,
        10,
        nullptr,
        nullptr,
        nullptr,
        Side::Buy,
        OrderType::Limit,
};

TEST_F(OrderBookFixture, PushValidSellLimitOrder)
{
        Order order = valid_sell_order_1;
        const auto& [log, asks, bids] = order_book.status();
        order_book.add_order(order);
        EXPECT_TRUE(bids.empty());
        EXPECT_TRUE(!log.empty());
        EXPECT_TRUE(!asks.empty());
        EXPECT_EQ(*asks.begin()->second.head, order);
}

TEST_F(OrderBookFixture, PushValidBuyLimitOrder)
{
        Order order = valid_buy_order_1;
        const auto& [log, asks, bids] = order_book.status();
        order_book.add_order(order);
        EXPECT_TRUE(asks.empty());
        EXPECT_TRUE(!log.empty());
        EXPECT_TRUE(!bids.empty());
        EXPECT_EQ(*bids.begin()->second.head, order);
}

TEST_F(OrderBookFixture, MatchFullSellLimitOrder)
{
        Order buy = valid_buy_order_1; // price 10, qty 5
        Order sell = valid_sell_order_1;
        sell.initial_qty = 5;
        sell.remaining_qty = 5;

        const auto& [log, asks, bids] = order_book.status();
        order_book.add_order(buy);
        order_book.add_order(sell);

        EXPECT_EQ(sell.remaining_qty, 0u);
        EXPECT_TRUE(bids.empty());
        EXPECT_TRUE(asks.empty());
        EXPECT_TRUE(!log.empty());
}

TEST_F(OrderBookFixture, MatchFullBuyLimitOrder)
{
        Order sell = valid_sell_order_1; // price 10, qty 10
        Order buy = valid_buy_order_1;
        buy.initial_qty = 10;
        buy.remaining_qty = 10;

        const auto& [log, asks, bids] = order_book.status();
        order_book.add_order(sell);
        order_book.add_order(buy);

        EXPECT_EQ(buy.remaining_qty, 0u);
        EXPECT_TRUE(asks.empty());
        EXPECT_TRUE(bids.empty());
        EXPECT_TRUE(!log.empty());
}

TEST_F(OrderBookFixture, MatchPartialSellLimitOrder)
{
        Order buy = valid_buy_order_1; // price 10, qty 5
        Order sell = valid_sell_order_1; // price 10, qty 10

        const auto& [log, asks, bids] = order_book.status();
        order_book.add_order(buy);
        order_book.add_order(sell);

        EXPECT_EQ(sell.remaining_qty, 5u);
        EXPECT_TRUE(bids.empty());
        ASSERT_FALSE(asks.empty());
        EXPECT_EQ(asks.begin()->first, sell.price);
        EXPECT_EQ(asks.begin()->second.order_count, 1u);
        EXPECT_EQ(asks.begin()->second.head->remaining_qty, 5u);
        EXPECT_TRUE(!log.empty());
}

TEST_F(OrderBookFixture, MatchPartialBuyLimitOrder)
{
        Order sell = valid_sell_order_1;
        sell.initial_qty = 5;
        sell.remaining_qty = 5;

        Order buy = valid_buy_order_1;
        buy.initial_qty = 10;
        buy.remaining_qty = 10;

        const auto& [log, asks, bids] = order_book.status();
        order_book.add_order(sell);
        order_book.add_order(buy);

        EXPECT_EQ(buy.remaining_qty, 5u);
        EXPECT_TRUE(asks.empty());
        ASSERT_FALSE(bids.empty());
        EXPECT_EQ(bids.begin()->first, buy.price);
        EXPECT_EQ(bids.begin()->second.order_count, 1u);
        EXPECT_EQ(bids.begin()->second.head->remaining_qty, 5u);
        EXPECT_TRUE(!log.empty());
}

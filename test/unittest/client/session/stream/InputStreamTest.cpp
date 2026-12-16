// Copyright 2019 Proyectos y Sistemas de Mantenimiento SL (eProsima).
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.


#include <uxr/agent/client/session/stream/InputStream.hpp>
#include <algorithm>
#include <cstring>
#include <map>
#include <queue>
#include <mutex>
#include <vector>

#include <gtest/gtest.h>

namespace eprosima {
namespace uxr {
namespace testing {

/****************************************************************************************
* None Input Stream.
****************************************************************************************/
class NoneInputStreamTest : public ::testing::Test
{
public:

    NoneInputStreamTest()
        : none_stream_{}
    {
    }

public:

    NoneInputStream none_stream_;
};

TEST_F(NoneInputStreamTest, PushMessage)
{
    uint8_t buf[128] = {0};
    InputMessagePtr input_message;

    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        input_message.reset(new InputMessage(buf, sizeof(buf)));
        ASSERT_TRUE(none_stream_.push_message(std::move(input_message)));
    }
    input_message.reset(new InputMessage(buf, sizeof(buf)));
    ASSERT_FALSE(none_stream_.push_message(std::move(input_message)));
}

TEST_F(NoneInputStreamTest, EmplaceMessage)
{
    uint8_t buf[128] = {0};

    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        ASSERT_TRUE(none_stream_.emplace_message(buf, sizeof(buf)));
    }
    ASSERT_FALSE(none_stream_.emplace_message(buf, sizeof(buf)));
}

TEST_F(NoneInputStreamTest, PopMessage)
{
    uint8_t buf[128] = {0};

    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        none_stream_.emplace_message(buf, sizeof(buf));
    }

    InputMessagePtr input_message;
    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        ASSERT_TRUE(none_stream_.pop_message(input_message));
    }
    ASSERT_FALSE(none_stream_.pop_message(input_message));
}

TEST_F(NoneInputStreamTest, Reset)
{
    uint8_t buf[128] = {0};

    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        none_stream_.emplace_message(buf, sizeof(buf));
    }

    InputMessagePtr input_message;
    ASSERT_TRUE(none_stream_.pop_message(input_message));
    none_stream_.reset();
    ASSERT_FALSE(none_stream_.pop_message(input_message));
}

/****************************************************************************************
* Best-Effort Input Stream.
****************************************************************************************/
class BestEffortInputStreamTest : public ::testing::Test
{
public:

    BestEffortInputStreamTest()
        : best_effort_stream_{}
    {
    }

public:

    BestEffortInputStream best_effort_stream_;
};

TEST_F(BestEffortInputStreamTest, PushMessage)
{
    uint8_t buf[128] = {0};
    InputMessagePtr input_message;

    input_message.reset(new InputMessage(buf, sizeof(buf)));
    ASSERT_FALSE(best_effort_stream_.push_message(0xFFFF, std::move(input_message)));
    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        input_message.reset(new InputMessage(buf, sizeof(buf)));
        ASSERT_TRUE(best_effort_stream_.push_message(i, std::move(input_message)));

        input_message.reset(new InputMessage(buf, sizeof(buf)));
        ASSERT_FALSE(best_effort_stream_.push_message(i, std::move(input_message)));
    }
    input_message.reset(new InputMessage(buf, sizeof(buf)));
    ASSERT_FALSE(best_effort_stream_.push_message(BEST_EFFORT_STREAM_DEPTH, std::move(input_message)));
}

TEST_F(BestEffortInputStreamTest, EmplaceMessage)
{
    uint8_t buf[128] = {0};

    ASSERT_FALSE(best_effort_stream_.emplace_message(0xFFFF, buf, sizeof(buf)));
    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        ASSERT_TRUE(best_effort_stream_.emplace_message(i, buf, sizeof(buf)));
        ASSERT_FALSE(best_effort_stream_.emplace_message(i, buf, sizeof(buf)));
    }
    ASSERT_FALSE(best_effort_stream_.emplace_message(BEST_EFFORT_STREAM_DEPTH, buf, sizeof(buf)));
}

TEST_F(BestEffortInputStreamTest, PopMessage)
{
    uint8_t buf[128] = {0};

    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        best_effort_stream_.emplace_message(i, buf, sizeof(buf));
    }

    InputMessagePtr input_message;
    for (uint16_t i = 0; i < BEST_EFFORT_STREAM_DEPTH; ++i)
    {
        ASSERT_TRUE(best_effort_stream_.pop_message(input_message));
    }
    ASSERT_FALSE(best_effort_stream_.pop_message(input_message));
}

TEST_F(BestEffortInputStreamTest, Reset)
{
    uint8_t buf[128] = {0};

    best_effort_stream_.emplace_message(0x0000, buf, sizeof(buf));
    ASSERT_FALSE(best_effort_stream_.emplace_message(0x0000, buf, sizeof(buf)));

    best_effort_stream_.reset();

    ASSERT_TRUE(best_effort_stream_.emplace_message(0x0000, buf, sizeof(buf)));
    best_effort_stream_.emplace_message(0x0001, buf, sizeof(buf));

    best_effort_stream_.reset();

    InputMessagePtr input_message;
    ASSERT_FALSE(best_effort_stream_.pop_message(input_message));
}

TEST_F(BestEffortInputStreamTest, BorderCases)
{
    uint8_t buf[128] = {0};

    ASSERT_FALSE(best_effort_stream_.emplace_message(SeqNum::ADD_RANGE[1], buf, sizeof(buf)));
    ASSERT_TRUE(best_effort_stream_.emplace_message(SeqNum::ADD_RANGE[1] - 1, buf, sizeof(buf)));
}

/****************************************************************************************
* Reliable Input Stream.
****************************************************************************************/
class ReliableInputStreamTest : public ::testing::Test
{
public:

    ReliableInputStreamTest()
        : reliable_stream_{}
    {
    }

    /* Pushes a message with one FRAGMENT submessage: 4 bytes of header, as the session ID has no client key,
     * 4 bytes of subheader and 'payload_size' bytes of payload, all of them set to 'payload'. */
    void push_fragment(
            uint16_t payload_size,
            uint8_t payload,
            bool last)
    {
        uint8_t flags = dds::xrce::FLAG_LITTLE_ENDIANNESS;
        if (last)
        {
            flags |= dds::xrce::FLAG_LAST_FRAGMENT;
        }
        std::vector<uint8_t> buf = {
            0x81, 0x80, 0x00, 0x00,
            dds::xrce::FRAGMENT, flags, static_cast<uint8_t>(payload_size), static_cast<uint8_t>(payload_size >> 8)
        };
        buf.resize(buf.size() + payload_size, payload);
        InputMessagePtr fragment(new InputMessage(buf.data(), buf.size()));
        ASSERT_TRUE(fragment->prepare_next_submessage());
        reliable_stream_.push_fragment(fragment);
    }

    /* Pushes FRAGMENT submessages, none of them the last one, until the message being reassembled,
     * header included, is 'size' bytes long. */
    void fill_fragmented_message(
            size_t size)
    {
        size_t remaining = size - 4;
        while (0 < remaining)
        {
            uint16_t payload_size = static_cast<uint16_t>(std::min<size_t>(remaining, UINT16_MAX));
            push_fragment(payload_size, 0xAA, false);
            remaining -= payload_size;
        }
    }

public:

    ReliableInputStream reliable_stream_;
};

TEST_F(ReliableInputStreamTest, PushMessage)
{
    uint8_t buf[128] = {0};
    InputMessagePtr input_message;

    input_message.reset(new InputMessage(buf, sizeof(buf)));
    ASSERT_FALSE(reliable_stream_.push_message(0xFFFF, std::move(input_message)));
    for (uint16_t i = 0; i < RELIABLE_STREAM_DEPTH; ++i)
    {
        input_message.reset(new InputMessage(buf, sizeof(buf)));
        ASSERT_TRUE(reliable_stream_.push_message(i, std::move(input_message)));

        input_message.reset(new InputMessage(buf, sizeof(buf)));
        ASSERT_FALSE(reliable_stream_.push_message(i, std::move(input_message)));
    }
    input_message.reset(new InputMessage(buf, sizeof(buf)));
    ASSERT_FALSE(reliable_stream_.push_message(RELIABLE_STREAM_DEPTH, std::move(input_message)));
}

TEST_F(ReliableInputStreamTest, EmplaceMessage)
{
    uint8_t buf[128] = {0};

    ASSERT_FALSE(reliable_stream_.emplace_message(0xFFFF, buf, sizeof(buf)));
    for (uint16_t i = 0; i < RELIABLE_STREAM_DEPTH; ++i)
    {
        ASSERT_TRUE(reliable_stream_.emplace_message(i, buf, sizeof(buf)));
        ASSERT_FALSE(reliable_stream_.emplace_message(i, buf, sizeof(buf)));
    }
    ASSERT_FALSE(reliable_stream_.emplace_message(RELIABLE_STREAM_DEPTH, buf, sizeof(buf)));
}

TEST_F(ReliableInputStreamTest, PopMessage)
{
    uint8_t buf[128] = {0};
    InputMessagePtr input_message;

    reliable_stream_.emplace_message(0x0000, buf, sizeof(buf));
    ASSERT_TRUE(reliable_stream_.pop_message(input_message));

    for (uint16_t i = 1; i < RELIABLE_STREAM_DEPTH + 1; ++i)
    {
        reliable_stream_.emplace_message(i, buf, sizeof(buf));
    }

    for (uint16_t i = 1; i < RELIABLE_STREAM_DEPTH + 1; ++i)
    {
        ASSERT_TRUE(reliable_stream_.pop_message(input_message));
    }
    ASSERT_FALSE(reliable_stream_.pop_message(input_message));
}

TEST_F(ReliableInputStreamTest, PushPopMessage)
{
    uint8_t buf[128] = {0};
    InputMessagePtr input_message;

    reliable_stream_.emplace_message(0x0000, buf, sizeof(buf));
    reliable_stream_.emplace_message(0x0002, buf, sizeof(buf));
    reliable_stream_.pop_message(input_message);

    ASSERT_FALSE(reliable_stream_.pop_message(input_message));
    reliable_stream_.emplace_message(0x0001, buf, sizeof(buf));
    ASSERT_TRUE(reliable_stream_.pop_message(input_message));
    ASSERT_TRUE(reliable_stream_.pop_message(input_message));
    ASSERT_FALSE(reliable_stream_.pop_message(input_message));
}

TEST_F(ReliableInputStreamTest, Reset)
{
    uint8_t buf[128] = {0};

    reliable_stream_.emplace_message(0x0000, buf, sizeof(buf));
    ASSERT_FALSE(reliable_stream_.emplace_message(0x0000, buf, sizeof(buf)));
    reliable_stream_.reset();
    ASSERT_TRUE(reliable_stream_.emplace_message(0x0000, buf, sizeof(buf)));

    reliable_stream_.emplace_message(0x0001, buf, sizeof(buf));
    reliable_stream_.reset();

    InputMessagePtr input_message;
    ASSERT_FALSE(reliable_stream_.pop_message(input_message));
}

TEST_F(ReliableInputStreamTest, ResetDiscardsFragments)
{
    /* A message with one FRAGMENT submessage: 4 bytes of header, as the session ID has no client key,
     * 4 bytes of subheader and 4 bytes of payload. */
    auto push_fragment = [this](uint8_t payload, bool last)
            {
                uint8_t flags = dds::xrce::FLAG_LITTLE_ENDIANNESS;
                if (last)
                {
                    flags |= dds::xrce::FLAG_LAST_FRAGMENT;
                }
                uint8_t buf[] = {
                    0x81, 0x80, 0x00, 0x00,
                    dds::xrce::FRAGMENT, flags, 0x04, 0x00,
                    payload, payload, payload, payload
                };
                InputMessagePtr fragment(new InputMessage(buf, sizeof(buf)));
                ASSERT_TRUE(fragment->prepare_next_submessage());
                reliable_stream_.push_fragment(fragment);
            };

    /* A client is interrupted in the middle of a fragmented message. */
    push_fragment(0xAA, false);
    reliable_stream_.reset();

    /* The first message of its next session holds the fragments of that session only. */
    push_fragment(0xBB, true);
    InputMessagePtr input_message;
    ASSERT_TRUE(reliable_stream_.pop_fragment_message(input_message));
    const uint8_t expected[] = {0x81, 0x80, 0x00, 0x00, 0xBB, 0xBB, 0xBB, 0xBB};
    ASSERT_EQ(input_message->get_len(), sizeof(expected));
    ASSERT_EQ(0, memcmp(input_message->get_buf(), expected, sizeof(expected)));

    /* A complete message that was not popped is discarded as well. */
    push_fragment(0xCC, true);
    reliable_stream_.reset();
    ASSERT_FALSE(reliable_stream_.pop_fragment_message(input_message));
}

TEST_F(ReliableInputStreamTest, FragmentWithoutPayloadIsDiscarded)
{
    /* A FRAGMENT submessage that declares 65535 bytes of payload but carries none. */
    uint8_t forged_buf[] = {
        0x81, 0x80, 0x00, 0x00,
        dds::xrce::FRAGMENT, dds::xrce::FLAG_LITTLE_ENDIANNESS, 0xFF, 0xFF
    };
    InputMessagePtr forged_fragment(new InputMessage(forged_buf, sizeof(forged_buf)));
    ASSERT_TRUE(forged_fragment->prepare_next_submessage());
    reliable_stream_.push_fragment(forged_fragment);

    /* A valid last FRAGMENT submessage with 4 bytes of payload. */
    uint8_t last_buf[] = {
        0x81, 0x80, 0x01, 0x00,
        dds::xrce::FRAGMENT, dds::xrce::FLAG_LITTLE_ENDIANNESS | dds::xrce::FLAG_LAST_FRAGMENT, 0x04, 0x00,
        0xBB, 0xBB, 0xBB, 0xBB
    };
    InputMessagePtr last_fragment(new InputMessage(last_buf, sizeof(last_buf)));
    ASSERT_TRUE(last_fragment->prepare_next_submessage());
    reliable_stream_.push_fragment(last_fragment);

    /* The reassembled message holds the bytes that were received only. */
    InputMessagePtr input_message;
    ASSERT_TRUE(reliable_stream_.pop_fragment_message(input_message));
    const uint8_t expected[] = {0x81, 0x80, 0x01, 0x00, 0xBB, 0xBB, 0xBB, 0xBB};
    ASSERT_EQ(input_message->get_len(), sizeof(expected));
    ASSERT_EQ(0, memcmp(input_message->get_buf(), expected, sizeof(expected)));
}

TEST_F(ReliableInputStreamTest, FragmentedMessageAtMaxSizeIsDelivered)
{
    /* A message of MAX_FRAGMENTED_MESSAGE_SIZE bytes, header included, ending with 4 bytes of payload. */
    fill_fragmented_message(MAX_FRAGMENTED_MESSAGE_SIZE - 4);
    push_fragment(4, 0xBB, true);

    /* The message is delivered complete. */
    InputMessagePtr input_message;
    ASSERT_TRUE(reliable_stream_.pop_fragment_message(input_message));
    ASSERT_EQ(input_message->get_len(), MAX_FRAGMENTED_MESSAGE_SIZE);
    const uint8_t expected_end[] = {0xBB, 0xBB, 0xBB, 0xBB};
    ASSERT_EQ(0, memcmp(input_message->get_buf() + MAX_FRAGMENTED_MESSAGE_SIZE - 4, expected_end,
            sizeof(expected_end)));
}

TEST_F(ReliableInputStreamTest, FragmentedMessageOverMaxSizeIsDiscarded)
{
    /* A message reaches MAX_FRAGMENTED_MESSAGE_SIZE bytes, header included, and one more byte exceeds it. */
    fill_fragmented_message(MAX_FRAGMENTED_MESSAGE_SIZE);
    push_fragment(1, 0xAA, false);

    /* The rest of that message, up to its last fragment, is discarded too: it is not delivered as a new message. */
    push_fragment(4, 0xAA, false);
    push_fragment(4, 0xAA, true);
    InputMessagePtr input_message;
    ASSERT_FALSE(reliable_stream_.pop_fragment_message(input_message));

    /* The next message is delivered complete. */
    push_fragment(4, 0xBB, true);
    ASSERT_TRUE(reliable_stream_.pop_fragment_message(input_message));
    const uint8_t expected[] = {0x81, 0x80, 0x00, 0x00, 0xBB, 0xBB, 0xBB, 0xBB};
    ASSERT_EQ(input_message->get_len(), sizeof(expected));
    ASSERT_EQ(0, memcmp(input_message->get_buf(), expected, sizeof(expected)));
}

TEST_F(ReliableInputStreamTest, FragmentedMessageOverMaxSizeInItsLastFragmentIsDiscarded)
{
    /* A message exceeds MAX_FRAGMENTED_MESSAGE_SIZE bytes, header included, in its last fragment. */
    fill_fragmented_message(MAX_FRAGMENTED_MESSAGE_SIZE);
    push_fragment(1, 0xAA, true);
    InputMessagePtr input_message;
    ASSERT_FALSE(reliable_stream_.pop_fragment_message(input_message));

    /* Nothing else is left to discard: the next message is delivered complete. */
    push_fragment(4, 0xBB, true);
    ASSERT_TRUE(reliable_stream_.pop_fragment_message(input_message));
    const uint8_t expected[] = {0x81, 0x80, 0x00, 0x00, 0xBB, 0xBB, 0xBB, 0xBB};
    ASSERT_EQ(input_message->get_len(), sizeof(expected));
    ASSERT_EQ(0, memcmp(input_message->get_buf(), expected, sizeof(expected)));
}

TEST_F(ReliableInputStreamTest, ResetStopsDiscardingFragments)
{
    /* A message exceeds MAX_FRAGMENTED_MESSAGE_SIZE bytes, header included, before its last fragment. */
    fill_fragmented_message(MAX_FRAGMENTED_MESSAGE_SIZE);
    push_fragment(1, 0xAA, false);

    /* After a reset, the first message is delivered complete. */
    reliable_stream_.reset();
    push_fragment(4, 0xBB, true);
    InputMessagePtr input_message;
    ASSERT_TRUE(reliable_stream_.pop_fragment_message(input_message));
    const uint8_t expected[] = {0x81, 0x80, 0x00, 0x00, 0xBB, 0xBB, 0xBB, 0xBB};
    ASSERT_EQ(input_message->get_len(), sizeof(expected));
    ASSERT_EQ(0, memcmp(input_message->get_buf(), expected, sizeof(expected)));
}

TEST_F(ReliableInputStreamTest, BorderCases)
{
    uint8_t buf[128] = {0};

    ASSERT_FALSE(reliable_stream_.emplace_message(RELIABLE_STREAM_DEPTH, buf, sizeof(buf)));
    ASSERT_TRUE(reliable_stream_.emplace_message(RELIABLE_STREAM_DEPTH - 1, buf, sizeof(buf)));
}

TEST_F(ReliableInputStreamTest, UpdateFromHeartbeat)
{
    uint8_t buf[128] = {0};

    reliable_stream_.update_from_heartbeat(0x0001, 0xFFFF);
    ASSERT_FALSE(reliable_stream_.emplace_message(0x0000, buf, sizeof(buf)));
    ASSERT_TRUE (reliable_stream_.emplace_message(0x0001, buf, sizeof(buf)));
}

TEST_F(ReliableInputStreamTest, FillAcknack)
{
    uint8_t buf[128] = {0};

    dds::xrce::ACKNACK_Payload acknack;
    reliable_stream_.fill_acknack(acknack);
    ASSERT_EQ(acknack.first_unacked_seq_num(), 0x0000);
    ASSERT_EQ(acknack.nack_bitmap().at(0), 0x00);
    ASSERT_EQ(acknack.nack_bitmap().at(1), 0x00);

    for (int i = 0; i < 16; ++i)
    {
        reliable_stream_.reset();
        reliable_stream_.emplace_message(i, buf, sizeof(buf));
        reliable_stream_.fill_acknack(acknack);
        ASSERT_EQ(acknack.first_unacked_seq_num(), 0x0000);

        uint16_t raw_bitmap = uint16_t((1 << i) - 1);
        ASSERT_EQ(acknack.nack_bitmap().at(0), (raw_bitmap & 0xFF00) >> 8);
        ASSERT_EQ(acknack.nack_bitmap().at(1), raw_bitmap & 0x00FF);
    }

    for (int i = 2; i < 16; ++i)
    {
        reliable_stream_.reset();
        reliable_stream_.emplace_message(i, buf, sizeof(buf));

        for (int j = 0; j < i - 1; ++j)
        {
            reliable_stream_.emplace_message(j, buf, sizeof(buf));
        }

        reliable_stream_.fill_acknack(acknack);
        ASSERT_EQ(acknack.first_unacked_seq_num(), 0x0000);

        uint16_t raw_bitmap = uint16_t(1 << (i - 1));
        ASSERT_EQ(acknack.nack_bitmap().at(0), (raw_bitmap & 0xFF00) >> 8);
        ASSERT_EQ(acknack.nack_bitmap().at(1), raw_bitmap & 0x00FF);
    }
}

} // namespace testing
} // namespace uxr
} // namespace eprosima

int main(
        int args,
        char** argv)
{
    ::testing::InitGoogleTest(&args, argv);
    return RUN_ALL_TESTS();
}

// Copyright 2026 Proyectos y Sistemas de Mantenimiento SL (eProsima).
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

#include <uxr/agent/utils/Time.hpp>

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>

namespace eprosima {
namespace uxr {
namespace testing {

/*
 * The Agent answers a client's TIMESTAMP with this time, which the client takes as nanoseconds
 * since 1970-01-01. It must be the system clock's on every platform.
 */
TEST(TimeTests, EpochTimeIsTheSystemClocks)
{
    using namespace std::chrono;

    int32_t sec = 0;
    uint32_t nsec = 0;
    const auto before = system_clock::now();
    time::get_epoch_time(sec, nsec);
    const auto after = system_clock::now();

    const nanoseconds epoch_time = seconds(sec) + nanoseconds(nsec);
    EXPECT_GE(epoch_time.count(), duration_cast<nanoseconds>(before.time_since_epoch()).count());
    EXPECT_LE(epoch_time.count(), duration_cast<nanoseconds>(after.time_since_epoch()).count());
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

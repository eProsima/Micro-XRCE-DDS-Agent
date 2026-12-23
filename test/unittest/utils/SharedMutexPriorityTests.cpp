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

#include <uxr/agent/utils/SharedMutexPriority.hpp>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <future>
#include <thread>
#include <vector>

namespace eprosima {
namespace uxr {
namespace testing {

using utils::ExclusiveLockPriority;
using utils::SharedLockPriority;
using utils::SharedMutexPriority;

/*
 * Three readers and two writers lock and unlock the same mutex in a loop for one second.
 */
void lock_from_readers_and_writers()
{
    SharedMutexPriority mtx;
    std::atomic<bool> stop{false};
    std::vector<std::thread> threads;

    for (int i = 0; i < 3; ++i)
    {
        threads.emplace_back([&]
                {
                    while (!stop)
                    {
                        SharedLockPriority lock{mtx};
                    }
                });
    }
    for (int i = 0; i < 2; ++i)
    {
        threads.emplace_back([&]
                {
                    while (!stop)
                    {
                        ExclusiveLockPriority lock{mtx};
                    }
                });
    }

    std::this_thread::sleep_for(std::chrono::seconds(1));
    stop = true;
    for (std::thread& thread : threads)
    {
        thread.join();
    }
}

/*
 * Readers and writers must not deadlock (issue #425).
 * The locking runs in a detached thread, so that a deadlock fails the test instead of hanging it.
 */
TEST(SharedMutexPriorityTests, ReadersAndWritersDoNotDeadlock)
{
    std::promise<void> done;
    std::future<void> finished = done.get_future();
    std::thread th{[](std::promise<void> done)
                   {
                       lock_from_readers_and_writers();
                       done.set_value();
                   },
                   std::move(done)};
    th.detach();

    EXPECT_TRUE(std::future_status::ready == finished.wait_for(std::chrono::seconds(10)))
        << "The readers and writers deadlocked";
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

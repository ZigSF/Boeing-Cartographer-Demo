/*
 * Copyright 2016 The Cartographer Authors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "cartographer/io/proto_stream.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cartographer/common/port.h"
#include "cartographer/mapping/proto/trajectory.pb.h"
#include "gtest/gtest.h"

namespace cartographer {
namespace io {
namespace {

class ProtoStreamTest : public ::testing::Test {
 protected:
  void SetUp() override { test_directory_ = "."; }

  std::string test_directory_;
};

TEST_F(ProtoStreamTest, WriteAndReadBack) {
  const std::string test_file = test_directory_ + "/test_trajectory.pbstream";
  {
    ProtoStreamWriter writer(test_file);
    for (int i = 0; i != 10; ++i) {
      mapping::proto::Trajectory trajectory;
      trajectory.add_node()->set_timestamp(i);
      writer.WriteProto(trajectory);
    }
    ASSERT_TRUE(writer.Close());
  }
  {
    ProtoStreamReader reader(test_file);
    for (int i = 0; i != 10; ++i) {
      mapping::proto::Trajectory trajectory;
      ASSERT_TRUE(reader.ReadProto(&trajectory));
      ASSERT_EQ(1, trajectory.node_size());
      EXPECT_EQ(i, trajectory.node(0).timestamp());
    }
    mapping::proto::Trajectory trajectory;
    EXPECT_FALSE(reader.ReadProto(&trajectory));
  }
  remove(test_file.c_str());
}

// Verifies that a malformed proto stream declaring a block size far larger
// than the remainder of the file is rejected without triggering a huge
// allocation. Regression test for a denial-of-service / memory-exhaustion
// bug where a crafted .pbstream could cause the reader to allocate up to
// 2^64 bytes before failing.
TEST_F(ProtoStreamTest, RefusesOverlyLargeBlockSize) {
  const std::string test_file =
      test_directory_ + "/test_malformed.pbstream";
  // Magic bytes for the proto stream format followed by a declared block
  // size of 2^63 (far larger than the file itself).
  const std::uint8_t bytes[] = {
      // kMagic = 0x7b1d1f7b5bf501db, little-endian.
      0xdb, 0x01, 0xf5, 0x5b, 0x7b, 0x1f, 0x1d, 0x7b,
      // Declared block size = 0x8000000000000000 (~9.2 exabytes),
      // little-endian.
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80,
  };
  {
    FILE* f = fopen(test_file.c_str(), "wb");
    ASSERT_NE(f, nullptr);
    ASSERT_EQ(sizeof(bytes), fwrite(bytes, 1, sizeof(bytes), f));
    fclose(f);
  }
  {
    ProtoStreamReader reader(test_file);
    mapping::proto::Trajectory trajectory;
    // Must return false promptly without attempting a huge allocation.
    EXPECT_FALSE(reader.ReadProto(&trajectory));
  }
  remove(test_file.c_str());
}

}  // namespace
}  // namespace io
}  // namespace cartographer

// Domain: native-foundation
#include "support/concepts.h"

#include <lapilli/test/check.hpp>

#include <memory>
#include <mutex>
#include <string>

namespace {

using thaleia::support::ExpectedValue;
using thaleia::support::Failure;

static_assert(ExpectedValue<int>);
static_assert(ExpectedValue<std::string>);
static_assert(ExpectedValue<std::unique_ptr<int>>); // 動かせれば、写せなくてよい
static_assert(!ExpectedValue<void>);
static_assert(!ExpectedValue<int&>);
static_assert(!ExpectedValue<std::mutex>); // 動かせない
static_assert(!ExpectedValue<Failure>);    // 失敗と見分けがつかない

} // namespace

LAPILLI_TEST("Expected に入れられる型の条件は、ビルドのときに確かめている") {
    LAPILLI_CHECK(ExpectedValue<bool>);
}

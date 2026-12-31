// Domain: native-foundation
#include "support/collation.h"
#include "support/json_shape.h"
#include "support/number.h"
#include "support/run_each.h"
#include "support/run_together.h"
#include "support/taken.h"

#include <lapilli/fs.hpp>
#include <lapilli/test/check.hpp>

#include <portus/json.hpp>

#include <cstddef>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace thaleia::support;
using portus::Json;

Json golden(const char* name) {
    constexpr std::size_t kMaxBytes = 1 << 20;
    const auto file = lapilli::fs::from_utf8(THALEIA_TESTS_DIR) / "support" / "golden" / name;
    return Json::parse(lapilli::fs::read_file(file, kMaxBytes).bytes);
}

} // namespace

LAPILLI_TEST("名前の並びは Node 版の localeCompare と同じ") {
    const Json groups = golden("collation.json"); // 1 行が、見分けの付かない組
    std::string failures;
    for (std::size_t i = 0; i < groups.items().size(); ++i) {
        const std::string& first = groups.items()[i].items().front().as_string();
        for (const Json& same : groups.items()[i].items())
            if (compare_names(first, same.as_string()) != 0)
                failures += "[" + first + "] = [" + same.as_string() + "]\n";
        for (std::size_t j = i + 1; j < groups.items().size(); ++j) {
            const std::string& later = groups.items()[j].items().front().as_string();
            if (compare_names(first, later) >= 0 || compare_names(later, first) <= 0)
                failures += "[" + first + "] < [" + later + "]\n";
        }
    }
    LAPILLI_CHECK_EQ(failures, std::string());
}

LAPILLI_TEST("丸めと数の書き方は JavaScript と同じ") {
    LAPILLI_CHECK_EQ(round_to_tenth(0.25), 0.3);
    LAPILLI_CHECK_EQ(round_to_tenth(-0.25), -0.2);
    LAPILLI_CHECK_EQ(round_to_thousandth(1.0005), 1.001);
    LAPILLI_CHECK_EQ(number_text(70.5), std::string("70.5"));
    LAPILLI_CHECK_EQ(number_text(1e21), std::string("1e+21"));
    LAPILLI_CHECK_EQ(number_text(std::numeric_limits<double>::quiet_NaN()), std::string("NaN"));
    LAPILLI_CHECK_EQ(rounded_text(2.5), std::string("3"));
    LAPILLI_CHECK_EQ(rounded_text(-0.4), std::string("0"));
    LAPILLI_CHECK_EQ(fixed_text(0.125, 2), std::string("0.13"));
    LAPILLI_CHECK_EQ(fixed_text(0.7, 2), std::string("0.70"));
}

LAPILLI_TEST("上限が小数なら切り捨てて数え、超えたかは小数のまま比べる") {
    LAPILLI_CHECK_EQ(taken(5, 2.5), std::size_t{2});
    LAPILLI_CHECK_EQ(taken(2, 2.5), std::size_t{2});
    LAPILLI_CHECK(is_cut(3, 2.5));
    LAPILLI_CHECK(!is_cut(2, 2.5));
    LAPILLI_CHECK_EQ(taken(5, std::numeric_limits<double>::infinity()), std::size_t{5});
}

LAPILLI_TEST("Node 版が TypeError になる形だけを、読めない形とする") {
    ShapeReader fine;
    LAPILLI_CHECK(fine.member(Json("text"), "name").is_null());
    LAPILLI_CHECK(fine.items(Json()).empty());
    LAPILLI_CHECK(!fine.is_broken());
    ShapeReader null_member;
    (void)null_member.member(Json(), "name");
    LAPILLI_CHECK(null_member.is_broken());
    ShapeReader not_list;
    (void)not_list.items(Json(3));
    LAPILLI_CHECK(not_list.is_broken());
}

LAPILLI_TEST("並べた仕事の答えは、頼んだ順に返る") {
    const auto [word, number] = run_together([] { return std::string("a"); }, [] { return 2; });
    LAPILLI_CHECK_EQ(word, std::string("a"));
    LAPILLI_CHECK_EQ(number, 2);
    const std::vector<std::size_t> squares =
        run_each(100, 4, [](std::size_t index) { return index * index; });
    LAPILLI_CHECK_EQ(squares.size(), std::size_t{100});
    for (std::size_t i = 0; i < squares.size(); ++i) LAPILLI_CHECK_EQ(squares[i], i * i);
    LAPILLI_CHECK(run_each(0, 4, [](std::size_t) { return 1; }).empty());
    LAPILLI_CHECK_THROWS_AS(run_each(3, 2,
                                     [](std::size_t index) -> int {
                                         if (index == 1) throw std::runtime_error("x");
                                         return 0;
                                     }),
                            std::runtime_error);
}

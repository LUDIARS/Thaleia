// Domain: evaluation
#include "text/normalize.h"

#include <lapilli/test/check.hpp>

#include <string>

using namespace thaleia::text;

LAPILLI_TEST("名前の表記ゆれを同じとみなす") {
    LAPILLI_CHECK_EQ(normalize_name("Player Move"), normalize_name("player-move"));
    LAPILLI_CHECK_EQ(normalize_name("spec/links"), normalize_name("SpecLinks"));
    LAPILLI_CHECK_EQ(normalize_name("ＵＩ"), std::string("ui"));
    LAPILLI_CHECK_EQ(normalize_name("　ﾃﾝｷ_予報. "), std::string("テンキ予報"));
    LAPILLI_CHECK_EQ(normalize_name("-_/ "), std::string());
}

LAPILLI_TEST("英数字の語と、2 文字以上の漢字とカタカナの塊を拾う") {
    LAPILLI_CHECK(token_set("Dodge Roll i-frames") == TokenSet({"dodge", "roll", "i-frames"}));
    LAPILLI_CHECK(token_set("the system of a feature").empty());
    LAPILLI_CHECK(token_set("回避アクションをする") == TokenSet({"回避アクション"}));
    LAPILLI_CHECK(token_set("a b c 回").empty());
}

LAPILLI_TEST("重なりは、小さい方の集まりを分母にする") {
    const TokenSet small = token_set("dodge roll");
    LAPILLI_CHECK_EQ(overlap_coefficient(small, token_set("dodge roll invincible frames cost")),
                     1.0);
    LAPILLI_CHECK_EQ(overlap_coefficient(small, token_set("inventory sorting")), 0.0);
    LAPILLI_CHECK_EQ(overlap_coefficient(TokenSet(), small), 0.0);
}

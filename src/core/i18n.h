#pragma once

#include <string>

namespace cpl::i18n {

enum class Lang {
    IT,
    EN
};

struct BiText {
    const char* it;
    const char* en;
    const char* get(Lang l) const { return l == Lang::IT ? it : en; }
};

inline const char* tr(Lang l, const char* it, const char* en) {
    return l == Lang::IT ? it : en;
}

inline const char* tr(Lang l, const BiText& bt) {
    return bt.get(l);
}

inline std::string tr_s(Lang l, const std::string& it, const std::string& en) {
    return l == Lang::IT ? it : en;
}

} // namespace cpl::i18n

#include "tokenizer.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

Tokenizer::Tokenizer() {
    initStopwords();
}

void Tokenizer::initStopwords() {
    // 常见中文停用词
    stopwords_ = {
        "的", "了", "在", "是", "我", "有", "和", "就", "不", "人",
        "都", "一", "一个", "上", "也", "很", "到", "说", "要", "去",
        "你", "会", "着", "没有", "看", "好", "自己", "这", "他", "她",
        "它", "们", "那", "些", "什么", "怎么", "如何", "为什么", "因为",
        "所以", "但是", "而且", "或者", "如果", "虽然", "可以", "已经",
        "还", "又", "把", "被", "从", "对", "让", "向", "与", "及",
        "等", "能", "将", "之", "其", "此", "该", "每", "各", "这个",
        "那个", "哪个", "多", "少", "大", "小", "中", "新", "更",
        "最", "以", "为", "于", "而", "则", "且", "但", "却", "并",
        "the", "a", "an", "is", "are", "was", "were", "be", "been",
        "being", "have", "has", "had", "do", "does", "did", "will",
        "would", "could", "should", "may", "might", "can", "shall",
        "of", "in", "to", "for", "with", "on", "at", "from", "by",
        "and", "or", "not", "no", "but", "if", "this", "that", "it",
        "as", "so", "up", "out", "about", "into", "over", "after"
    };
}

void Tokenizer::loadDict(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line;
    while (std::getline(f, line)) {
        // 去除空白
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);
        if (line.empty() || line[0] == '#') continue;
        // 取第一个空格前的词
        auto pos = line.find(' ');
        std::string word = (pos != std::string::npos) ? line.substr(0, pos) : line;
        if (!word.empty()) {
            dict_.insert(word);
            int len = (int)word.size();
            if (len > maxWordLen_) maxWordLen_ = len;
        }
    }
}

bool Tokenizer::isChineseChar(const std::string& ch) const {
    if (ch.size() == 3) {
        unsigned char b0 = ch[0], b1 = ch[1], b2 = ch[2];
        // CJK Unified Ideographs: U+4E00 - U+9FFF (UTF-8: E4B880 - E9BFA0)
        if (b0 >= 0xE4 && b0 <= 0xE9) return true;
    }
    return false;
}

std::vector<std::string> Tokenizer::tokenize(const std::string& text) const {
    std::vector<std::string> tokens;

    // 先判断是否主要是英文
    bool hasDict = !dict_.empty();
    int asciiCount = 0, totalCount = 0;
    for (char c : text) {
        if ((unsigned char)c < 0x80) asciiCount++;
        totalCount++;
    }

    // 英文文本：按空格和标点分词
    if (!hasDict || (totalCount > 0 && asciiCount * 100 / totalCount > 70)) {
        std::string word;
        for (size_t i = 0; i < text.size(); i++) {
            char c = text[i];
            if (std::isalpha((unsigned char)c)) {
                word += std::tolower((unsigned char)c);
            } else {
                if (!word.empty()) {
                    if (word.size() > 1 && stopwords_.find(word) == stopwords_.end())
                        tokens.push_back(word);
                    word.clear();
                }
            }
        }
        if (!word.empty() && word.size() > 1 && stopwords_.find(word) == stopwords_.end())
            tokens.push_back(word);
        return tokens;
    }

    // 中文文本：正向最大匹配
    size_t i = 0;
    while (i < text.size()) {
        unsigned char b = text[i];
        if (b < 0x80) {
            // ASCII字符
            if (std::isalpha(b)) {
                std::string word;
                while (i < text.size() && std::isalpha((unsigned char)text[i])) {
                    word += std::tolower((unsigned char)text[i]);
                    i++;
                }
                if (word.size() > 1 && stopwords_.find(word) == stopwords_.end())
                    tokens.push_back(word);
            } else {
                i++;
            }
            continue;
        }

        // 多字节UTF-8字符
        int charLen = 1;
        if ((b & 0xE0) == 0xC0) charLen = 2;
        else if ((b & 0xF0) == 0xE0) charLen = 3;
        else if ((b & 0xF8) == 0xF0) charLen = 4;

        // 正向最大匹配
        bool matched = false;
        for (int len = std::min(maxWordLen_, (int)(text.size() - i)); len > charLen; len--) {
            std::string candidate = text.substr(i, len);
            if (dict_.find(candidate) != dict_.end()) {
                if (stopwords_.find(candidate) == stopwords_.end())
                    tokens.push_back(candidate);
                i += len;
                matched = true;
                break;
            }
        }
        if (!matched) {
            // 单字
            std::string ch = text.substr(i, charLen);
            if (stopwords_.find(ch) == stopwords_.end() && isChineseChar(ch))
                tokens.push_back(ch);
            i += charLen;
        }
    }
    return tokens;
}

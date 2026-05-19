#pragma once
#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>

class Tokenizer {
public:
    Tokenizer();
    // 基于字典的正向最大匹配分词
    std::vector<std::string> tokenize(const std::string& text) const;
    void loadDict(const std::string& path);

private:
    std::unordered_set<std::string> dict_;
    std::unordered_set<std::string> stopwords_;
    int maxWordLen_ = 1;
    void initStopwords();
    // 按单字符切分（回退策略）
    bool isChineseChar(const std::string& ch) const;
};

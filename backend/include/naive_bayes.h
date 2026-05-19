#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <map>

struct ClassificationResult {
    std::string predicted;
    std::map<std::string, double> probabilities;
};

class NaiveBayes {
public:
    void train(const std::vector<std::pair<std::string, std::vector<std::string>>>& data);
    ClassificationResult predict(const std::vector<std::string>& tokens) const;
    std::string getReport(const std::string& text, const std::vector<std::string>& tokens,
                          const ClassificationResult& result) const;
    const std::vector<std::string>& getCategories() const { return categories_; }
    bool isTrained() const { return trained_; }

    // 模型持久化
    void saveModel(const std::string& path) const;
    bool loadModel(const std::string& path);

private:
    bool trained_ = false;
    std::vector<std::string> categories_;
    std::unordered_map<std::string, double> priorLog_;  // log P(c)
    // condLog_[category][word] = log P(w|c)
    std::unordered_map<std::string, std::unordered_map<std::string, double>> condLog_;
    int vocabSize_ = 0;
    // 每个类别的总词数
    std::unordered_map<std::string, int> classTotalWords_;
};

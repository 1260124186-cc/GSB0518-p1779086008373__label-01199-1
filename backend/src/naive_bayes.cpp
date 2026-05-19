#include "naive_bayes.h"
#include <cmath>
#include <sstream>
#include <fstream>
#include <algorithm>
#include <unordered_set>
#include <numeric>
#include <iomanip>

void NaiveBayes::train(const std::vector<std::pair<std::string, std::vector<std::string>>>& data) {
    std::unordered_map<std::string, int> classDocCount;
    std::unordered_map<std::string, std::unordered_map<std::string, int>> wordCount;
    std::unordered_set<std::string> vocab;
    int totalDocs = (int)data.size();

    for (auto& [cat, tokens] : data) {
        classDocCount[cat]++;
        for (auto& w : tokens) {
            wordCount[cat][w]++;
            classTotalWords_[cat]++;
            vocab.insert(w);
        }
    }

    vocabSize_ = (int)vocab.size();
    categories_.clear();
    for (auto& [cat, cnt] : classDocCount) {
        categories_.push_back(cat);
        priorLog_[cat] = std::log((double)cnt / totalDocs);
    }
    std::sort(categories_.begin(), categories_.end());

    // 拉普拉斯平滑
    for (auto& cat : categories_) {
        int total = classTotalWords_[cat];
        for (auto& w : vocab) {
            int count = 0;
            auto it = wordCount[cat].find(w);
            if (it != wordCount[cat].end()) count = it->second;
            condLog_[cat][w] = std::log((double)(count + 1) / (total + vocabSize_));
        }
    }
    trained_ = true;
}

ClassificationResult NaiveBayes::predict(const std::vector<std::string>& tokens) const {
    ClassificationResult result;
    if (!trained_ || tokens.empty()) {
        if (!categories_.empty()) result.predicted = categories_[0];
        return result;
    }

    std::map<std::string, double> scores;
    for (auto& cat : categories_) {
        double score = priorLog_.at(cat);
        int total = classTotalWords_.at(cat);
        double defaultLog = std::log(1.0 / (total + vocabSize_));
        for (auto& w : tokens) {
            auto catIt = condLog_.find(cat);
            if (catIt != condLog_.end()) {
                auto wIt = catIt->second.find(w);
                if (wIt != catIt->second.end())
                    score += wIt->second;
                else
                    score += defaultLog;
            }
        }
        scores[cat] = score;
    }

    // log-sum-exp 转概率
    double maxScore = -1e300;
    for (auto& [cat, s] : scores)
        if (s > maxScore) maxScore = s;

    double sumExp = 0;
    for (auto& [cat, s] : scores)
        sumExp += std::exp(s - maxScore);

    double logSumExp = maxScore + std::log(sumExp);
    for (auto& [cat, s] : scores)
        result.probabilities[cat] = std::exp(s - logSumExp);

    double maxProb = -1;
    for (auto& [cat, p] : result.probabilities) {
        if (p > maxProb) {
            maxProb = p;
            result.predicted = cat;
        }
    }
    return result;
}

std::string NaiveBayes::getReport(const std::string& text, const std::vector<std::string>& tokens,
                                   const ClassificationResult& result) const {
    std::ostringstream oss;
    oss << "========== 文本分类报告 ==========\n\n";
    oss << "【输入文本】\n" << text.substr(0, 200);
    if (text.size() > 200) oss << "...";
    oss << "\n\n";
    oss << "【分词结果】(" << tokens.size() << " 个词)\n";
    for (size_t i = 0; i < tokens.size() && i < 30; i++) {
        if (i > 0) oss << " / ";
        oss << tokens[i];
    }
    if (tokens.size() > 30) oss << " ...";
    oss << "\n\n";
    oss << "【预测类别】" << result.predicted << "\n\n";
    oss << "【各类别概率】\n";
    for (auto& [cat, prob] : result.probabilities) {
        oss << "  " << cat << ": " << std::fixed << std::setprecision(4) << (prob * 100) << "%\n";
    }
    oss << "\n==================================\n";
    return oss.str();
}

void NaiveBayes::saveModel(const std::string& path) const {
    std::ofstream f(path);
    if (!f.is_open()) return;
    // 格式: categories, vocabSize, then per-category data
    f << categories_.size() << " " << vocabSize_ << "\n";
    for (auto& cat : categories_) {
        f << cat << " " << priorLog_.at(cat) << " " << classTotalWords_.at(cat) << " "
          << condLog_.at(cat).size() << "\n";
        for (auto& [w, logp] : condLog_.at(cat)) {
            f << w << " " << std::setprecision(15) << logp << "\n";
        }
    }
}

bool NaiveBayes::loadModel(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return false;
    int numCat;
    f >> numCat >> vocabSize_;
    categories_.clear();
    for (int i = 0; i < numCat; i++) {
        std::string cat;
        double prior;
        int totalWords, numWords;
        f >> cat >> prior >> totalWords >> numWords;
        categories_.push_back(cat);
        priorLog_[cat] = prior;
        classTotalWords_[cat] = totalWords;
        for (int j = 0; j < numWords; j++) {
            std::string w;
            double logp;
            f >> w >> logp;
            condLog_[cat][w] = logp;
        }
    }
    trained_ = true;
    return true;
}

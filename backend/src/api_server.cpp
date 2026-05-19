#include "api_server.h"
#include "httplib.h"
#include <iostream>
#include <sstream>

// 简易JSON转义
static std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c;
        }
    }
    return out;
}

// 从JSON字符串中提取 "text" 字段值
static std::string extractTextField(const std::string& body) {
    auto pos = body.find("\"text\"");
    if (pos == std::string::npos) return "";
    pos = body.find(':', pos);
    if (pos == std::string::npos) return "";
    pos = body.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    pos++; // skip opening quote
    std::string result;
    while (pos < body.size() && body[pos] != '"') {
        if (body[pos] == '\\' && pos + 1 < body.size()) {
            pos++;
            switch (body[pos]) {
                case 'n': result += '\n'; break;
                case 't': result += '\t'; break;
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                default: result += body[pos];
            }
        } else {
            result += body[pos];
        }
        pos++;
    }
    return result;
}

// 解析 JSON 字符串中指定索引处的字符串值（用于从 {"text":"xxx"} 中取 "xxx"）
static bool extractQuotedString(const std::string& s, size_t from, std::string& out) {
    if (from >= s.size() || s[from] != '"') return false;
    size_t p = from + 1;
    out.clear();
    while (p < s.size() && s[p] != '"') {
        if (s[p] == '\\' && p + 1 < s.size()) {
            p++;
            switch (s[p]) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                default: out += s[p];
            }
        } else {
            out += s[p];
        }
        p++;
    }
    return p < s.size();
}

// 从 body 中解析 {"texts": ["t1","t2",...]} 数组
static std::vector<std::string> extractTextsArray(const std::string& body) {
    std::vector<std::string> result;
    auto keyPos = body.find("\"texts\"");
    if (keyPos == std::string::npos) return result;
    auto colon = body.find(':', keyPos + 7);
    if (colon == std::string::npos) return result;
    auto lbracket = body.find('[', colon + 1);
    if (lbracket == std::string::npos) return result;

    size_t p = lbracket + 1;
    while (p < body.size() && body[p] != ']') {
        while (p < body.size() && (body[p] == ' ' || body[p] == '\t' || body[p] == '\n' || body[p] == '\r')) p++;
        if (p >= body.size() || body[p] == ']') break;
        if (body[p] != '"') {
            result.push_back("");
            // 跳过当前元素直到下一个逗号或 ]
            int depth = 0;
            while (p < body.size() && !(depth == 0 && (body[p] == ',' || body[p] == ']'))) {
                if (body[p] == '"') {
                    p++;
                    while (p < body.size() && body[p] != '"') {
                        if (body[p] == '\\' && p + 1 < body.size()) p++;
                        p++;
                    }
                } else if (body[p] == '[' || body[p] == '{') {
                    depth++;
                } else if (body[p] == ']' || body[p] == '}') {
                    if (depth > 0) depth--;
                }
                p++;
            }
            if (p < body.size() && body[p] == ',') p++;
            continue;
        }
        std::string val;
        if (extractQuotedString(body, p, val)) {
            result.push_back(val);
            // 跳过闭合引号
            p++;
            while (p < body.size() && body[p] != ',' && body[p] != ']') p++;
            if (p < body.size() && body[p] == ',') p++;
        } else {
            break;
        }
    }
    return result;
}

void startServer(NaiveBayes& model, Tokenizer& tokenizer, int port) {
    httplib::Server svr;

    // CORS
    svr.set_pre_routing_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        return httplib::Server::HandlerResponse::Unhandled;
    });

    // OPTIONS preflight
    svr.Options(".*", [](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.status = 204;
    });

    // 首页 - API 接口文档
    svr.Get("/", [&](const httplib::Request&, httplib::Response& res) {
        std::string json = R"JSON({
  "service": "AI 文本分类器 (朴素贝叶斯)",
  "version": "1.0.0",
  "description": "基于朴素贝叶斯算法的中文新闻文本分类服务，支持体育/科技/娱乐/财经/教育五大类别",
  "endpoints": [
    {
      "method": "GET",
      "path": "/",
      "description": "API 接口文档（当前页面）"
    },
    {
      "method": "GET",
      "path": "/api/health",
      "description": "健康检查",
      "response": { "status": "ok", "trained": true }
    },
    {
      "method": "GET",
      "path": "/api/categories",
      "description": "获取支持的分类类别列表",
      "response": { "categories": ["体育", "娱乐", "教育", "科技", "财经"] }
    },
    {
      "method": "POST",
      "path": "/api/classify",
      "description": "对输入文本进行分类，返回预测类别、各类别概率、分词结果和分类报告",
      "request": { "Content-Type": "application/json", "body": { "text": "要分类的文本内容" } },
      "response": {
        "predicted": "体育",
        "probabilities": { "体育": 0.999, "科技": 0.0003, "娱乐": 0.0002, "财经": 0.0003, "教育": 0.0002 },
        "tokens": ["分词1", "分词2"],
        "report": "文本分类报告..."
      }
    },
    {
      "method": "POST",
      "path": "/api/classify/batch",
      "description": "批量文本分类，逐条校验，单条失败不影响其他条，非法项在对应 index 返回 error 字段",
      "request": { "Content-Type": "application/json", "body": { "texts": ["文本1", "文本2"] } },
      "response": {
        "results": [
          { "predicted": "体育", "probabilities": { "体育": 0.999 }, "tokens": [], "report": "..." },
          { "error": "文本为空" }
        ],
        "total": 2
      }
    },
    {
      "method": "POST",
      "path": "/api/tokenize",
      "description": "对输入文本进行分词，返回分词结果",
      "request": { "Content-Type": "application/json", "body": { "text": "要分词的文本内容" } },
      "response": { "tokens": ["词1", "词2"], "count": 2 }
    }
  ],
  "examples": {
    "classify": "curl -X POST http://localhost:8081/api/classify -H 'Content-Type: application/json' -d '{\"text\": \"NBA季后赛湖人队击败勇士队\"}'",
    "classify_batch": "curl -X POST http://localhost:8081/api/classify/batch -H 'Content-Type: application/json' -d '{\"texts\": [\"NBA季后赛湖人队击败勇士队\", \"人工智能技术在自动驾驶领域取得突破\"]}'",
    "tokenize": "curl -X POST http://localhost:8081/api/tokenize -H 'Content-Type: application/json' -d '{\"text\": \"人工智能技术在自动驾驶领域取得突破\"}'"
  }
})JSON";
        res.set_content(json, "application/json; charset=utf-8");
    });

    // 健康检查
    svr.Get("/api/health", [&](const httplib::Request&, httplib::Response& res) {
        res.set_content("{\"status\":\"ok\",\"trained\":" +
            std::string(model.isTrained() ? "true" : "false") + "}", "application/json");
    });

    // 获取支持的类别
    svr.Get("/api/categories", [&](const httplib::Request&, httplib::Response& res) {
        std::ostringstream oss;
        oss << "{\"categories\":[";
        auto& cats = model.getCategories();
        for (size_t i = 0; i < cats.size(); i++) {
            if (i > 0) oss << ",";
            oss << "\"" << jsonEscape(cats[i]) << "\"";
        }
        oss << "]}";
        res.set_content(oss.str(), "application/json");
    });

    // 文本分类
    svr.Post("/api/classify", [&](const httplib::Request& req, httplib::Response& res) {
        std::string text = extractTextField(req.body);
        if (text.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"请提供text字段\"}", "application/json");
            return;
        }
        if (!model.isTrained()) {
            res.status = 500;
            res.set_content("{\"error\":\"模型未训练\"}", "application/json");
            return;
        }

        auto tokens = tokenizer.tokenize(text);
        auto result = model.predict(tokens);
        std::string report = model.getReport(text, tokens, result);

        std::ostringstream oss;
        oss << "{\"predicted\":\"" << jsonEscape(result.predicted) << "\",";
        oss << "\"probabilities\":{";
        bool first = true;
        for (auto& [cat, prob] : result.probabilities) {
            if (!first) oss << ",";
            oss << "\"" << jsonEscape(cat) << "\":" << prob;
            first = false;
        }
        oss << "},\"tokens\":[";
        for (size_t i = 0; i < tokens.size(); i++) {
            if (i > 0) oss << ",";
            oss << "\"" << jsonEscape(tokens[i]) << "\"";
        }
        oss << "],\"report\":\"" << jsonEscape(report) << "\"}";
        res.set_content(oss.str(), "application/json");
    });

    // 批量文本分类
    svr.Post("/api/classify/batch", [&](const httplib::Request& req, httplib::Response& res) {
        std::vector<std::string> texts = extractTextsArray(req.body);
        if (texts.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"请提供texts数组\"}", "application/json");
            return;
        }
        if (!model.isTrained()) {
            res.status = 500;
            res.set_content("{\"error\":\"模型未训练\"}", "application/json");
            return;
        }

        std::ostringstream oss;
        oss << "{\"results\":[";
        for (size_t i = 0; i < texts.size(); i++) {
            if (i > 0) oss << ",";
            const std::string& text = texts[i];
            if (text.empty()) {
                oss << "{\"index\":" << i << ",\"error\":\"文本为空\"}";
                continue;
            }

            auto tokens = tokenizer.tokenize(text);
            auto result = model.predict(tokens);
            std::string report = model.getReport(text, tokens, result);

            oss << "{\"predicted\":\"" << jsonEscape(result.predicted) << "\",";
            oss << "\"probabilities\":{";
            bool first = true;
            for (auto& [cat, prob] : result.probabilities) {
                if (!first) oss << ",";
                oss << "\"" << jsonEscape(cat) << "\":" << prob;
                first = false;
            }
            oss << "},\"tokens\":[";
            for (size_t j = 0; j < tokens.size(); j++) {
                if (j > 0) oss << ",";
                oss << "\"" << jsonEscape(tokens[j]) << "\"";
            }
            oss << "],\"report\":\"" << jsonEscape(report) << "\"}";
        }
        oss << "],\"total\":" << texts.size() << "}";
        res.set_content(oss.str(), "application/json");
    });

    // 分词测试
    svr.Post("/api/tokenize", [&](const httplib::Request& req, httplib::Response& res) {
        std::string text = extractTextField(req.body);
        if (text.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"请提供text字段\"}", "application/json");
            return;
        }
        auto tokens = tokenizer.tokenize(text);
        std::ostringstream oss;
        oss << "{\"tokens\":[";
        for (size_t i = 0; i < tokens.size(); i++) {
            if (i > 0) oss << ",";
            oss << "\"" << jsonEscape(tokens[i]) << "\"";
        }
        oss << "],\"count\":" << tokens.size() << "}";
        res.set_content(oss.str(), "application/json");
    });

    std::cout << "Server started on port " << port << std::endl;
    svr.listen("0.0.0.0", port);
}

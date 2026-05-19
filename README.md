## How to Run

```bash
docker-compose up --build -d
```

服务启动后，API 地址为 `http://localhost:8081`。

测试分类接口：

```bash
curl -X POST http://localhost:8081/api/classify \
  -H "Content-Type: application/json" \
  -d '{"text": "湖人队今天在NBA季后赛中击败勇士队，詹姆斯砍下三双"}'
```

测试分词接口：

```bash
curl -X POST http://localhost:8081/api/tokenize \
  -H "Content-Type: application/json" \
  -d '{"text": "人工智能技术在自动驾驶领域取得突破"}'
```

停止服务：

```bash
docker-compose down
```

## Services

| 服务 | 端口 | 说明 |
|------|------|------|
| backend | 8081 → 8080 | 朴素贝叶斯文本分类 API |

API 接口列表：

| 方法 | 路径 | 说明 |
|------|------|------|
| GET | `/api/health` | 健康检查 |
| GET | `/api/categories` | 获取支持的分类类别 |
| POST | `/api/classify` | 文本分类（body: `{"text": "..."}`) |
| POST | `/api/tokenize` | 分词测试（body: `{"text": "..."}`) |

## 测试账号

纯后端项目，无需登录账号。直接通过 API 接口调用即可。

## 题目内容

AI 文本分类器（朴素贝叶斯）—— 用 C++ 实现朴素贝叶斯算法，对新闻文本数据集进行分词（结合字典匹配）、词频统计、概率计算；支持输入任意文本，判断其所属类别（体育、科技、娱乐、财经、教育），生成分类报告。

### 技术实现

- 语言：C++17
- 分词：正向最大匹配算法 + 自定义词典 + 停用词过滤
- 分类：朴素贝叶斯算法，拉普拉斯平滑，log-sum-exp 概率归一化
- HTTP 服务：cpp-httplib（header-only 库）
- 内置 95 条中文新闻训练数据，覆盖 5 个类别
- 支持模型持久化（保存/加载）

### 分类报告示例

```
========== 文本分类报告 ==========

【输入文本】
湖人队今天在NBA季后赛中击败勇士队，詹姆斯砍下三双

【分词结果】(6 个词)
湖人队 / NBA / 季后赛 / 勇士队 / 詹姆斯 / 三双

【预测类别】体育

【各类别概率】
  体育: 99.9812%
  娱乐: 0.0045%
  教育: 0.0012%
  科技: 0.0098%
  财经: 0.0033%

==================================
```

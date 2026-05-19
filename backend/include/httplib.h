// Minimal HTTP server - POSIX sockets based
#pragma once

#include <string>
#include <functional>
#include <map>
#include <vector>
#include <thread>
#include <cstring>
#include <iostream>
#include <sstream>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

namespace httplib {

struct Request {
    std::string method;
    std::string path;
    std::string body;
    std::map<std::string, std::string> headers;
};

struct Response {
    int status = 200;
    std::string body;
    std::string content_type;
    std::map<std::string, std::string> headers;

    void set_content(const std::string& b, const std::string& ct) {
        body = b;
        content_type = ct;
    }
    void set_header(const std::string& key, const std::string& val) {
        headers[key] = val;
    }
};

class Server {
public:
    enum class HandlerResponse { Handled, Unhandled };
    using Handler = std::function<void(const Request&, Response&)>;
    using PreRoutingHandler = std::function<HandlerResponse(const Request&, Response&)>;

    void Get(const std::string& pattern, Handler handler) {
        routes_.push_back({"GET", pattern, handler});
    }
    void Post(const std::string& pattern, Handler handler) {
        routes_.push_back({"POST", pattern, handler});
    }
    void Options(const std::string&, Handler handler) {
        options_handler_ = handler;
    }
    void set_pre_routing_handler(PreRoutingHandler handler) {
        pre_routing_ = handler;
    }

    bool listen(const std::string&, int port) {
        int server_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd < 0) return false;
        int opt = 1;
        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        struct sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(port);
        if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            close(server_fd); return false;
        }
        if (::listen(server_fd, 128) < 0) {
            close(server_fd); return false;
        }
        while (true) {
            struct sockaddr_in ca{};
            socklen_t cl = sizeof(ca);
            int cfd = accept(server_fd, (struct sockaddr*)&ca, &cl);
            if (cfd < 0) continue;
            std::thread([this, cfd]() { handle_client(cfd); }).detach();
        }
        close(server_fd);
        return true;
    }

private:
    struct Route { std::string method, pattern; Handler handler; };
    std::vector<Route> routes_;
    Handler options_handler_;
    PreRoutingHandler pre_routing_;

    void handle_client(int fd) {
        std::string raw;
        char buf[8192];
        while (true) {
            int n = recv(fd, buf, sizeof(buf) - 1, 0);
            if (n <= 0) break;
            buf[n] = '\0';
            raw += buf;
            if (raw.find("\r\n\r\n") != std::string::npos) break;
        }
        if (raw.empty()) { close(fd); return; }

        Request req;
        Response res;
        auto le = raw.find("\r\n");
        std::istringstream iss(raw.substr(0, le));
        std::string ver;
        iss >> req.method >> req.path >> ver;

        auto hs = le + 2, he = raw.find("\r\n\r\n");
        std::istringstream hss(raw.substr(hs, he - hs));
        std::string hl;
        while (std::getline(hss, hl)) {
            if (!hl.empty() && hl.back() == '\r') hl.pop_back();
            auto c = hl.find(':');
            if (c != std::string::npos) {
                std::string k = hl.substr(0, c), v = hl.substr(c + 1);
                while (!v.empty() && v[0] == ' ') v.erase(0, 1);
                for (auto& ch : k) ch = std::tolower(ch);
                req.headers[k] = v;
            }
        }

        int content_length = 0;
        auto ci = req.headers.find("content-length");
        if (ci != req.headers.end()) content_length = std::stoi(ci->second);
        req.body = raw.substr(he + 4);
        while ((int)req.body.size() < content_length) {
            int n = recv(fd, buf, std::min((int)sizeof(buf) - 1, content_length - (int)req.body.size()), 0);
            if (n <= 0) break;
            req.body += std::string(buf, n);
        }

        if (pre_routing_) pre_routing_(req, res);

        if (req.method == "OPTIONS" && options_handler_) {
            options_handler_(req, res);
        } else {
            bool matched = false;
            for (auto& r : routes_) {
                if (r.method == req.method && req.path == r.pattern) {
                    r.handler(req, res);
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                res.status = 404;
                res.set_content("{\"error\":\"not found\"}", "application/json");
            }
        }

        std::ostringstream resp;
        resp << "HTTP/1.1 " << res.status << " OK\r\n";
        if (!res.content_type.empty()) resp << "Content-Type: " << res.content_type << "\r\n";
        resp << "Content-Length: " << res.body.size() << "\r\n";
        for (auto& [k, v] : res.headers) resp << k << ": " << v << "\r\n";
        resp << "Connection: close\r\n\r\n" << res.body;
        std::string rs = resp.str();
        send(fd, rs.c_str(), rs.size(), 0);
        close(fd);
    }
};

} // namespace httplib

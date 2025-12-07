#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/version.hpp>
#include <boost/asio.hpp>
#include <pqxx/pqxx>
#include <iostream>
#include <fstream>
#include <thread>
#include <sstream>

using tcp = boost::asio::ip::tcp;
namespace http = boost::beast::http;
namespace beast = boost::beast;
namespace net = boost::asio;

// --- Utils ---
std::string load_file(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return "<h1>404 - File not found</h1>";
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

std::string int_to_string(int n) { return std::to_string(n); }

// --- DB ---
pqxx::connection db("dbname=appcpp user=postgres password=1234 host=localhost port=5432");

std::string get_users_html() {
    pqxx::work txn(db);
    pqxx::result r = txn.exec("SELECT id, name, age FROM employee ORDER BY id");

    std::string html = "<table class='table table-bordered'><thead><tr>"
        "<th>ID</th><th>Name</th><th>Age</th><th>Action</th></tr></thead><tbody>";

    for (auto row : r) {
        html += "<tr><td>" + int_to_string(row["id"].as<int>()) + "</td>";
        html += "<td>" + row["name"].as<std::string>() + "</td>";
        html += "<td>" + int_to_string(row["age"].as<int>()) + "</td>";
        html += "<td><a href='/delete?id=" + int_to_string(row["id"].as<int>()) +
            "' class='btn btn-danger btn-sm'>Delete</a></td></tr>";
    }
    html += "</tbody></table>";
    return html;
}

void insert_user(const std::string& name, int age) {
    pqxx::work txn(db);
    std::string sql = "INSERT INTO employee (name, age,address) VALUES (" +
        txn.quote(name) + ", " + txn.quote(age) + ", " + txn.quote("nabeul") + ")";
    txn.exec(sql);
    txn.commit();
}

void delete_user(int id) {
    pqxx::work txn(db);
    std::string sql = "DELETE FROM employee WHERE id=" + int_to_string(id);
    txn.exec(sql);
    txn.commit();
}

// --- HTTP Handler ---
template<class Body, class Allocator, class Send>
void handle_request(http::request<Body, http::basic_fields<Allocator>>&& req, Send&& send) {
    http::response<http::string_body> res{ http::status::ok, req.version() };
    res.set(http::field::content_type, "text/html; charset=utf-8");
    res.keep_alive(req.keep_alive());

    try {
        std::string target = std::string(req.target());

        if ((req.method() == http::verb::get) && (target == "/" || target == "/index.html")) {
            res.body() = load_file("index.html");
        }
        else if ((req.method() == http::verb::get) && (target == "/users")) {
            res.body() = get_users_html();
        }
        else if ((req.method() == http::verb::post) && target.find("/insert") == 0) {
            std::string body = req.body();
            std::string name;
            int age = 0;
            size_t p1 = body.find("name=");
            size_t p2 = body.find("&age=");
            if (p1 != std::string::npos && p2 != std::string::npos) {
                name = body.substr(p1 + 5, p2 - (p1 + 5));
                age = std::stoi(body.substr(p2 + 5));
            }
            insert_user(name, age);
            res.body() = "<p>User inserted!</p>" + get_users_html();
        }
        else if ((req.method() == http::verb::get) && target.find("/delete") == 0) {
            size_t pos = target.find("id=");
            if (pos != std::string::npos) {
                int id = std::stoi(target.substr(pos + 3));
                delete_user(id);
            }
            res.body() = "<p>User deleted!</p>" + get_users_html();
        }
        else {
            res.result(http::status::not_found);
            res.body() = "<h1>404 Not Found</h1>";
        }
    }
    catch (const std::exception& e) {
        res.result(http::status::internal_server_error);
        res.body() = "<h1>Error:</h1><pre>" + std::string(e.what()) + "</pre>";
    }

    res.prepare_payload();
    return send(std::move(res));
}

// --- Session ---
void do_session(tcp::socket socket) {
    try {
        beast::flat_buffer buffer;
        http::request<http::string_body> req;
        http::read(socket, buffer, req);

        auto const send_lambda = [&](auto&& response) {
            http::write(socket, response);
            };

        handle_request(std::move(req), send_lambda);
        socket.shutdown(tcp::socket::shutdown_send);
    }
    catch (...) {}
}

// --- Main ---
int main() {
    try {
        net::io_context ioc{ 1 };
        tcp::acceptor acceptor{ ioc, {tcp::v4(), 8084} };

        std::cout << "✅ Server running at http://localhost:8084\n";

        for (;;) {
            tcp::socket socket{ ioc };
            acceptor.accept(socket);
            std::thread(&do_session, std::move(socket)).detach();
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << std::endl;
    }
}

#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <iostream>
#include <string>
#include<cstdlib>
#include <fstream>
namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;

// Handles an HTTP server connection
void handle_request(tcp::socket& socket) {
    beast::error_code ec;

    // This buffer is used to store incoming data
    beast::flat_buffer buffer;

    // Read a request
    http::request<http::string_body> req;
    http::read(socket, buffer, req, ec);
    if (ec == http::error::end_of_stream)
        return; // Client closed connection
    if (ec) {
        std::cout << "read: " << ec.message() << std::endl;
        return;
    }
    // Check if the request is for "/"
    if (req.target() == "/") {
        // Construct the HTML response
        std::ifstream if_("index.html");
        std::string con_t ((std::istreambuf_iterator<char>(if_)), std::istreambuf_iterator<char>());
      
       

        std::string html_content = "<html><body><h1>Hello from Boost.Beast!</h1><p>This is a simple HTML page.</p></body></html>";
        if( !con_t.empty())
            html_content.assign(con_t);
        http::response<http::string_body> res{ http::status::ok, req.version() };
        res.set(http::field::server, "Boost.Beast HTTP Server");
        res.set(http::field::content_type, "text/html");
        res.content_length(html_content.size());
        res.body() = html_content;
        res.prepare_payload();

        // Send the response
        http::write(socket, res, ec);
        if (ec)
            return;
            //std::cout << "write: " << ec.message() << std::endl;
    }
    else  if (req.target()=="/smartvoit") {
        // Construct the HTML response
        std::ifstream if_("voiture.html");
        std::string con_t((std::istreambuf_iterator<char>(if_)), std::istreambuf_iterator<char>());



        std::string html_content = "<html><body><h1>Hello from Boost.Beast!</h1><p>This is a simple HTML page.</p></body></html>";
        if (!con_t.empty())
            html_content.assign(con_t);
        http::response<http::string_body> res{ http::status::ok, req.version() };
        res.set(http::field::server, "Boost.Beast HTTP Server");
        res.set(http::field::content_type, "text/html");
        res.content_length(html_content.size());
        res.body() = html_content;
        res.prepare_payload();

        // Send the response
        http::write(socket, res, ec);
        if (ec)
            return;
        //std::cout << "write: " << ec.message() << std::endl;

    }
    else {
        // Handle other paths (e.g., 404 Not Found)
        http::response<http::string_body> res{ http::status::not_found, req.version() };
        res.set(http::field::server, "Boost.Beast HTTP Server");
        res.set(http::field::content_type, "text/html");
       
        res.body() = "<html><body><h1>404 Not Found</h1></body></html>";
        res.prepare_payload();
        http::write(socket, res, ec);
        if (ec)
            return;
            //std::cout << "write: " << ec.message() << std::endl;
    }

    // Close the socket
    socket.shutdown(tcp::socket::shutdown_send, ec);
}

int main() {
    try {
        net::io_context ioc;
        tcp::acceptor acceptor{ ioc, {tcp::v4(), 8086} }; // Listen on port 8080

        std::cout << "Server listening on port 8086..." << std::endl;

        while (true) {
            tcp::socket socket{ ioc };
            acceptor.accept(socket); // Accept a new connection
            handle_request(socket);  // Handle the request
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
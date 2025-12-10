#include "HTTPclient.h"
#include "root_certificates.hpp"

#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/beast/version.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/error.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/locale.hpp>
#include <regex>
#include <iostream>
#include <sstream>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
namespace ssl = net::ssl;
using tcp = net::ip::tcp;

// ============================================================================
//  URL Parsing Helper
// ============================================================================
ParsedURL ParsedURL::parse(const std::string& url_in) {
    ParsedURL result;
    std::string url = url_in;
    const std::string http_pref = "http://";
    const std::string https_pref = "https://";

    if (url.compare(0, https_pref.length(), https_pref) == 0) {
        result.protocol = "https";
        url = url.substr(https_pref.length());
    } else if (url.compare(0, http_pref.length(), http_pref) == 0) {
        result.protocol = "http";
        url = url.substr(http_pref.length());
    } else {
        result.protocol = "http"; // Default
    }

    size_t slashPos = url.find('/');
    if (slashPos != std::string::npos) {
        result.target = url.substr(slashPos);
        result.host = url.substr(0, slashPos);
    } else {
        result.target = "/";
        result.host = url;
    }

    size_t portPos = result.host.find(':');
    if (portPos != std::string::npos) {
        result.port = result.host.substr(portPos + 1);
        result.host = result.host.substr(0, portPos);
    } else {
        result.port = (result.protocol == "https") ? "443" : "80";
    }

    return result;
}

// ============================================================================
//  Charset & Transcoding Helpers
// ============================================================================
std::string extractCharset(const std::string& content_type, const std::string& body) {
    std::string charset;
    std::regex charsetPattern(R"(charset\s*=\s*['"]?([^\s;"'>]+))", std::regex::icase);
    std::smatch match;

    if (std::regex_search(content_type, match, charsetPattern)) {
        if (match.size() > 1) return match[1];
    }

    std::regex metaPattern(R"(<meta[^>]*charset\s*=\s*['"]?([^\s;"'>]+))", std::regex::icase);
    if (std::regex_search(body, match, metaPattern)) {
        if (match.size() > 1) return match[1];
    }

    return "";
}

std::string transcodeToUtf8(std::string data, const std::string& charset) {
    if (charset.empty() || charset == "UTF-8" || charset == "utf-8") {
        return data;
    }
    try {
        boost::locale::generator gen;
        std::locale loc = gen(""); 
        return boost::locale::conv::between(data, "UTF-8", charset);
    } catch (const std::exception& e) {
        std::cerr << "Charset conversion failed: " << e.what() << std::endl;
        return data; // Return original if conversion fails
    }
}

// ============================================================================
//  HTTP Client Implementation
// ============================================================================
template <typename StreamType>
http::response<http::dynamic_body> 
HTTPclient::performTransaction(StreamType& stream, const std::string& host, const std::string& target, int version) {
    
    http::request<http::string_body> req{ http::verb::get, target, version };
    req.set(http::field::host, host);
    req.set(http::field::user_agent, BOOST_BEAST_VERSION_STRING);

    http::write(stream, req);

    beast::flat_buffer buffer;
    http::response<http::dynamic_body> res;
    http::read(stream, buffer, res);

    return res;
}

void HTTPclient::performGetRequest(const std::string& url_in, int version) {
    ParsedURL url = ParsedURL::parse(url_in);
    performGetRequest(url.host, url.port, url.target, version);
}

void HTTPclient::performGetRequest(const std::string& host, const std::string& port, const std::string& target, int version) {
    net::io_context ioc;
    tcp::resolver resolver(ioc);
    
    try {
        auto const results = resolver.resolve(host, port);

        if (port == "443" || port == "https") {
            ssl::context ctx(ssl::context::tlsv12_client);
            load_root_certificates(ctx);
            ctx.set_verify_mode(ssl::verify_none);

            beast::ssl_stream<beast::tcp_stream> stream(ioc, ctx);

            if (!SSL_set_tlsext_host_name(stream.native_handle(), host.c_str())) {
                throw beast::system_error{
                    beast::error_code{static_cast<int>(::ERR_get_error()), net::error::get_ssl_category()}
                };
            }

            beast::get_lowest_layer(stream).connect(results);
            stream.handshake(ssl::stream_base::client);

            auto res = performTransaction(stream, host, target, version);

            if (res.result() == http::status::moved_permanently ||
                res.result() == http::status::found ||
                res.result() == http::status::temporary_redirect) {
                
                auto newLocation = res.find(http::field::location);
                if (newLocation != res.end()) {
                    std::string newLink(newLocation->value());

                    performGetRequest(newLink, version); 
                    return; 
                }
            }

            processResponse(res);

            beast::error_code ec;
            stream.shutdown(ec);
            if (ec == net::error::eof) ec = {}; 
            if (ec) std::cerr << "SSL shutdown error: " << ec.message() << std::endl;

        } else {
            beast::tcp_stream stream(ioc);
            stream.connect(results);

            auto res = performTransaction(stream, host, target, version);

            if (res.result() == http::status::moved_permanently ||
                res.result() == http::status::found ||
                res.result() == http::status::temporary_redirect) {
                
                auto newLocation = res.find(http::field::location);
                if (newLocation != res.end()) {
                    std::string newLink(newLocation->value());
                    // std::cout << "Redirecting to: " << newLink << std::endl;
                    performGetRequest(newLink, version);
                    return;
                }
            }

            processResponse(res);

            beast::error_code ec;
            stream.socket().shutdown(tcp::socket::shutdown_both, ec);
            if (ec && ec != beast::errc::not_connected) throw beast::system_error{ ec };
        }

    } catch (const std::exception& ex) {
        std::cerr << "Error in GET request: " << ex.what() << std::endl;
    }
}

void HTTPclient::processResponse(const http::response<http::dynamic_body>& res) {
    response_body = beast::buffers_to_string(res.body().data());

    std::string content_type = "";
    auto ct = res.find(http::field::content_type);
    if (ct != res.end()) {
        content_type = std::string(ct->value());
    }

    std::string charset = extractCharset(content_type, response_body);

    if (!charset.empty()) {
        response_body = transcodeToUtf8(response_body, charset);
    }
}

std::string HTTPclient::getData() {
    return response_body;
}
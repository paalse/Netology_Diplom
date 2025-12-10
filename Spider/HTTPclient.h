#pragma once

#include <string>
#include <vector>
#include <boost/beast/http.hpp>

struct ParsedURL {
    std::string protocol;
    std::string host;
    std::string port;
    std::string target;
    
    static ParsedURL parse(const std::string& url);
};

class HTTPclient {
public:
    void performGetRequest(const std::string& url, int version);
    void performGetRequest(const std::string& host, const std::string& port, const std::string& target, int version);

    std::string getData();

private:
    std::string response_body;

    template <typename StreamType>
    boost::beast::http::response<boost::beast::http::dynamic_body> 
    performTransaction(StreamType& stream, const std::string& host, const std::string& target, int version);

    void processResponse(const boost::beast::http::response<boost::beast::http::dynamic_body>& res);
};
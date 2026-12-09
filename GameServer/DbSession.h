//
// Created by pshpjr on 26. 12. 9..
//

#ifndef CMAKESERVER_DBSESSION_H
#define CMAKESERVER_DBSESSION_H
#include "Result.h"

#include <boost/asio/awaitable.hpp>
#include <boost/mysql/connection_pool.hpp>
#include <boost/mysql/results.hpp>



class DbSession
{
    enum class QueryExecuteErr
    {
        SUCCESS,
        CONNECTION_ERROR,
        QUERY_ERROR,
        UNKNOWN_ERROR
    };

public:
    DbSession(boost::mysql::pooled_connection&& conn): _conn{std::move(conn)} {}

    ~DbSession()
    {

    }

    //  실패시 재시도 한다.
    auto Execute(const std::string& query) -> boost::asio::awaitable<psh::Result<boost::mysql::results,QueryExecuteErr>>;

    //  내부에서 실패할 경우 트랜잭션 전체를 재시도 한다. 에러는 커넥션 오류 때문이며 로직적인 문제로 발생하지 않는다고 생각한다.
    auto Transaction(std::function<void(DbSession&)> func) -> boost::asio::awaitable<void>;

private:
    boost::mysql::pooled_connection _conn;
};



#endif //CMAKESERVER_DBSESSION_H

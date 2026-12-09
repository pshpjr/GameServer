/*
 *
 * 추후 분산된 데이터베이스 처리를 한 클래스로 몰아넣기 위한 클래스
 *
 *
 */


// //
// // Created by pshpj on 24. 12. 19.
// //
//
 #ifndef DATABASEHANDLER_H
 #define DATABASEHANDLER_H

 #include "Logger.h"
 #include "Metrics.h"


#include <boost/asio.hpp>
#include <boost/mysql.hpp>

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

class DbSession;
// 데이터베이스 접속 정보를 저장할 구조체
struct DatabaseConfig
{
    //접속 url
    std::string host;
    std::string user;
    std::string password;
    std::string database;
    int port;
};

class DatabaseManager
{
public:
    enum class Err
    {
        Success,
        Timeout,
    };

    using DbFunc = std::function<boost::asio::awaitable<void>(DbSession& conn)>;

    struct DbTask
    {
        DbTask(DbFunc func) : created(psh::metrics::Histogram::TimePoint::Now()), func(func){}

        psh::metrics::Histogram::TimePoint created;
        DbFunc func;
    };

    class DbStrand : public  std::enable_shared_from_this<DbStrand>
    {
    public:
        explicit DbStrand(DatabaseManager& manager) : _manager(manager), _strand{boost::asio::make_strand(manager._ioContext)} {}

        void Post(const std::string& query);
        void Post(DbFunc func);

    private:
        boost::asio::awaitable<void> ProcessQueeue();

        DatabaseManager& _manager;
        boost::asio::strand<boost::asio::io_context::executor_type> _strand;

        bool _isRunning = false;
        std::deque<DbTask> _queries;
    };

    DatabaseManager(int numThreads, int numConnections, DatabaseConfig dbConfig);
    ~DatabaseManager();

    void stop();

    boost::asio::awaitable<void>ExecuteQuery(const DbTask&task);

    std::shared_ptr<DbStrand> CreateDbStrand() { return std::make_shared<DbStrand>(*this); }
    void Post(DbFunc func);

private:
    static boost::mysql::pool_params MakePoolParams(const DatabaseConfig& dbConfig, int numConnections);

    const int _numThreads;
    const int _numConnections;
    DatabaseConfig _dbConfig;  // DB 접속 정보 구성

    boost::asio::io_context _ioContext;
    boost::mysql::connection_pool _pool;
    boost::asio::executor_work_guard<boost::asio::io_context::executor_type> _workGuard;
    std::vector<std::jthread> _ioThreads;

    Logger _logger{L"DatabaseManager.txt"};
    psh::metrics::Histogram _queueWaitMetric = psh::metrics::Registry::CreateTimeHistogram(
        "db.queue.wait.duration", "time from Post until the DB starts the query");
    psh::metrics::Gauge _queueMetric = psh::metrics::Registry::CreateGauge("db.queue.size", "queued DB jobs");
};

#endif //DATABASEHANDLER_H
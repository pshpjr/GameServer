//
// Created by pshpj on 24. 12. 19.
//

#include "DatabaseManager.h"

#include <chrono>

using namespace std::chrono_literals;
using namespace boost::asio;
using namespace boost::mysql;
using duration = chrono::duration<double, std::milli>;

namespace
{
    constexpr int SLOW_QUERY_THRESHOLD_MS = 500;
}

pool_params DatabaseManager::MakePoolParams(const DatabaseConfig& dbConfig, int numConnections)
{
    pool_params params;
    params.server_address.emplace_host_and_port(dbConfig.host, static_cast<unsigned short>(dbConfig.port));
    params.username = dbConfig.user;
    params.password = dbConfig.password;
    params.database = dbConfig.database;
    params.initial_size = static_cast<std::size_t>(numConnections);
    params.max_size = static_cast<std::size_t>(numConnections);
    params.thread_safe = true;
    return params;
}

void DatabaseManager::DbStrand::Post(const std::string& query, OnComplete onComplete)
{
    post(_strand, [this, query, onComplete, self = shared_from_this()]()
    {
        _queries.push_back({query,std::move(onComplete)});
        _manager._queueMetric.Add(1);
        if (!_isRunning)
        {
            _isRunning = true;
            co_spawn(_strand, ProcessQueeue(), detached);
        }
    });
}

awaitable<void> DatabaseManager::DbStrand::ProcessQueeue()
{
    auto self = shared_from_this();

    while (!_queries.empty())
    {
        auto task = std::move(_queries.front());
        _queries.pop_front();
        _manager._queueMetric.Add(-1);

        co_await _manager.ExecuteQuery(task);
    }
    _isRunning = false;
}

DatabaseManager::DatabaseManager(int numThreads, int numConnections, DatabaseConfig dbConfig)
    : _numThreads(numThreads), _numConnections(numConnections),
      _dbConfig(std::move(dbConfig)), _ioContext(numThreads),
      _pool(_ioContext, MakePoolParams(_dbConfig, numConnections)),
      _workGuard(make_work_guard(_ioContext))
{
    _pool.async_run(detached);

    for (int i = 0; i < _numThreads; ++i)
    {
        _ioThreads.emplace_back([this]() { _ioContext.run(); });
    }
}

DatabaseManager::~DatabaseManager()
{
    stop();

    for (auto& thread : _ioThreads)
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }
}

void DatabaseManager::stop()
{
    _pool.cancel();
    _workGuard.reset();
}

awaitable<duration> DatabaseManager::ExecuteQuery(const DbTask& task)
{
    _queueWaitMetric.RecordSince(task.created);

    duration elapsed{};
    results result;
    bool success = false;

    try {
        auto conn = co_await _pool.async_get_connection(use_awaitable);

        const auto metricStart = psh::metrics::Histogram::TimePoint::Now();
        auto startTime = std::chrono::steady_clock::now();
        co_await conn->async_execute(task.query, result, use_awaitable);
        elapsed = std::chrono::steady_clock::now() - startTime;
        _queryMetric.RecordSince(metricStart);
        _queryOkMetric.Add();
        success = true;

        if (elapsed.count() > SLOW_QUERY_THRESHOLD_MS)
        {
            _logger.Write(L"Slow", Logger::LogLevel::Debug, L"slow %lld ms, Query: %S",
                          static_cast<long long>(elapsed.count()), task.query.c_str());
        }
    } catch (const std::exception& e) {
        _queryErrorMetric.Add();
        _logger.Write(L"Error", Logger::LogLevel::Error, L"DB operation failed: Query: %S, Error: %S",
                      task.query.c_str(), e.what());
    }

    // 쿼리 실패만 catch 한다. 콜백에서 난 예외로 콜백이 다시 불리면 안 된다.
    if (task.onComplete)
    {
        try {
            task.onComplete(success ? Err::Success : Err::Timeout, result);
        } catch (const std::exception& e) {
            _logger.Write(L"Error", Logger::LogLevel::Error, L"DB callback threw: Query: %S, Error: %S",
                          task.query.c_str(), e.what());
        }
    }

    co_return elapsed;
}

void DatabaseManager::Post(const std::string& query, OnComplete onComplete)
{
    co_spawn(_ioContext,
        [this, task = DbTask{query, std::move(onComplete)}]() -> awaitable<void>
        {
            co_await ExecuteQuery(task);
        }, detached);
}

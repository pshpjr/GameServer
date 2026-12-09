//
// Created by pshpj on 24. 12. 19.
//

#include "DatabaseManager.h"

#include "DbSession.h"

#include <chrono>

using namespace std::chrono_literals;
using namespace boost::asio;
using namespace boost::mysql;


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

void DatabaseManager::DbStrand::Post(const std::string& query)
{
    post(_strand, [this, query, self = shared_from_this()]()
    {
        _queries.push_back({[query](DbSession& conn)-> awaitable<void>
        {
           auto result = co_await conn.Execute(query);
        }});
        _manager._queueMetric.Add(1);

        if (!_isRunning)
        {
            _isRunning = true;
            co_spawn(_strand, ProcessQueeue(), detached);
        }
    });
}

void DatabaseManager::DbStrand::Post(DbFunc func)
{
    post(_strand, [this, func = std::move(func), self = shared_from_this()]()
    {
        _queries.push_back({func});
        _manager._queueMetric.Add(1);
        if (!_isRunning)
        {
            _isRunning = true;
            co_spawn(_strand, ProcessQueeue(), boost::asio::detached);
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

awaitable<void> DatabaseManager::ExecuteQuery(const DbTask& task)
{
    _queueWaitMetric.RecordSince(task.created);
    const auto start = psh::metrics::Histogram::TimePoint::Now();

    bool ok = false;
    try
    {
        auto conn = DbSession(co_await _pool.async_get_connection(use_awaitable));
        co_await task.func(conn);
        ok = true;
    }
    catch (const std::exception& e)
    {
        // 로거 호출 방식 확인 필요
    }
}
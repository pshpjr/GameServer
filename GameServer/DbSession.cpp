//
// Created by pshpjr on 26. 12. 9..
//

#include "DbSession.h"

#include "Metrics.h"

#include <boost/asio/as_tuple.hpp>
#include <boost/asio/use_awaitable.hpp>

namespace
{
    struct QueryMetrics
    {
        psh::metrics::Histogram duration;
        psh::metrics::Counter ok;
        psh::metrics::Counter error;
    };

    const QueryMetrics& GetQueryMetrics()
    {
        static const auto metrics = []
        {
            using psh::metrics::Registry;
            return QueryMetrics{
                Registry::CreateTimeHistogram("db.query.duration", "query time"),
                Registry::CreateCounter("db.queries", "executed queries", {{"result", "ok"}}),
                Registry::CreateCounter("db.queries", "executed queries", {{"result", "error"}}),
            };
        }();
        return metrics;
    }
}

auto DbSession::Execute(const std::string& query)-> boost::asio::awaitable<psh::Result<boost::mysql::results,QueryExecuteErr>>
{
    auto& metrics = GetQueryMetrics();
    auto metricStart = psh::metrics::Histogram::TimePoint::Now();

    boost::mysql::results result;
    boost::mysql::diagnostics diag;
    auto [ec] = co_await _conn->async_execute(query, result, diag,
        boost::asio::as_tuple(boost::asio::use_awaitable));

    if (ec)
    {
        metrics.duration.RecordSince(metricStart);
        metrics.error.Add();
        co_return QueryExecuteErr::UNKNOWN_ERROR;
    }

    metrics.duration.RecordSince(metricStart);
    metrics.ok.Add();

    co_return psh::Result<boost::mysql::results,QueryExecuteErr>{result};
}
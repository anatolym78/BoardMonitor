#include "imitator.hh"

#include <algorithm>
#include <random>

#include "../data/generator.hh"
#include "../data/series_generator.hh"
#include "../data/serializer.hh"

#include <qfile.h>
#include <qtextstream.h>
#include <qjsondocument.h>

namespace radio {
namespace driver {

DriverImitator::DriverImitator() : loop_timer_(new QTimer(this)) {
    connect(loop_timer_, &QTimer::timeout, this, &DriverImitator::onLoopTimerTimeout);
    loop_timer_->setTimerType(Qt::PreciseTimer);
}

void DriverImitator::setDelay(int delay) {
    send_delay_ = delay;
}

void DriverImitator::enableAck(bool enable) {
    enable_ack_ = enable;
}

void DriverImitator::enableShutdown(bool enable) {
    enable_shutdown_ = enable;
}

int DriverImitator::loopIntervalMs() const {
    // Round-robin: ускоряем тик в N раз, чтобы каждый борт получал ~тот же rate, что при N=1.
    return std::max(1, kBaseLoopIntervalMs / std::max(1, board_count_));
}

void DriverImitator::updateLoopInterval() {
    if (!loop_timer_) {
        return;
    }
    const int interval = loopIntervalMs();
    loop_timer_->setInterval(interval);
}

void DriverImitator::setBoardCount(int count) {
    board_count_ = count > 0 ? count : 1;
    if (next_board_index_ >= board_count_) {
        next_board_index_ = 0;
    }
    updateLoopInterval();
}

void DriverImitator::start() {
    if (state_ == State::kConnected) {
        return;
    }

    state_ = State::kConnected;
    emitStateChanged(state_);

    board_clock_.start();
    updateLoopInterval();
    loop_timer_->start(loopIntervalMs());
}

void DriverImitator::stop() {
    auto expected = State::kConnected;
    // CAS: если было kConnected — атомарно ставим kDisconnected и возвращаем true.
    if (!state_.compare_exchange_strong(expected, State::kDisconnected)) {
        return;
    }

    emitStateChanged(State::kDisconnected);
    loop_timer_->stop();

    is_shutdown_ = false;
    counters_ = {0, 0};
}

void DriverImitator::write(const QString& data) {
    if (state_ != State::kConnected || is_shutdown_) {
        return;
    }

    if (enable_ack_ && !is_shutdown_) {
        ack_data_ = data;
    }


	QJsonDocument json_doc = QJsonDocument::fromJson(data.toUtf8());
	auto intendedData = json_doc.toJson(QJsonDocument::Indented);
    QFile file("output_data.json");
    file.open(QIODevice::WriteOnly);
    QTextStream textStream(&file);
    textStream << intendedData;
    file.close();
}

void DriverImitator::onLoopTimerTimeout() {
    enum {
        kMaxShutdownCounter = 100
    };

    if (state_ != State::kConnected) {
        return;
    }

    if (!is_shutdown_) {
        ++counters_.send;
        if (counters_.send >= send_delay_) {
            counters_.send = 0;

            const int board_id = next_board_index_;
            next_board_index_ = (next_board_index_ + 1) % board_count_;

            auto params = data::ParameterSeriesGenerator::generate(
                10,
                board_clock_.nsecsElapsed() / 1000,
                board_id,
                board_count_);
            emitDataAvailable(QString::fromStdString(
                data::JSONParameterSerializer::serialize(params)));

            std::lock_guard lg(ack_data_mtx_);
            if (!ack_data_.isEmpty()) {
                emitDataAvailable(ack_data_);
                ack_data_.clear();
            }
        }
    }

    if (!enable_shutdown_) {
        return;
    }

    // 0.1% chance that the driver will shutdown
    if (!is_shutdown_) {
        std::random_device device;
        std::mt19937 gen(device());
        std::uniform_int_distribution dist(0, 1000);

        is_shutdown_ = dist(gen) == 1000;
        if (is_shutdown_) {
            emitStateChanged(State::kDisconnected);
        }

        return;
    }

    ++counters_.shutdown;
    if (counters_.shutdown >= kMaxShutdownCounter) {
        counters_.shutdown = 0;
        is_shutdown_ = false;

        emitStateChanged(State::kConnected);
    }
}

} // namespace driver
} // namespace radio

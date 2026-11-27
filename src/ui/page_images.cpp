#include "ui/page_images.hpp"

#include <QRunnable>

#include <algorithm>
#include <atomic>

namespace peertype::ui {
namespace {

constexpr std::size_t keptResults = 3;
constexpr float defaultPixelsPerPoint = 2.0F;
constexpr float maxPixelsPerPoint = 8.0F;

class PageResponse : public QQuickImageResponse, public QRunnable {
  public:
    PageResponse(std::shared_ptr<typst::Result> result, std::size_t page, QSize requested)
        : result_(std::move(result)), page_(page), requested_(requested) {
        setAutoDelete(false);
    }

    [[nodiscard]] QQuickTextureFactory *textureFactory() const override {
        return QQuickTextureFactory::textureFactoryForImage(image_);
    }
    [[nodiscard]] QString errorString() const override { return error_; }
    // The preview no longer wants it (the page changed again, or the pane was resized): a
    // drawing not yet started is skipped, so stale requests do not hold up newer ones.
    void cancel() override { cancelled_ = true; }

    void run() override {
        if (cancelled_) {
            error_ = QStringLiteral("No longer wanted");
        } else if (!result_ || page_ >= result_->pages().size()) {
            error_ = QStringLiteral("This page is no longer in the document");
        } else {
            const typst::PageInfo &info = result_->pages()[page_];
            float scale = defaultPixelsPerPoint;
            if (requested_.width() > 0 && info.width > 0)
                scale = static_cast<float>(requested_.width() / info.width);
            image_ = result_->render(page_, std::clamp(scale, 0.1F, maxPixelsPerPoint));
            if (image_.isNull())
                error_ = QStringLiteral("The page could not be drawn");
        }
        emit finished();
    }

  private:
    std::shared_ptr<typst::Result> result_;
    std::size_t page_;
    QSize requested_;
    QImage image_;
    QString error_;
    std::atomic<bool> cancelled_{false};
};

} // namespace

void PageSource::add(std::shared_ptr<typst::Result> result) {
    const std::lock_guard lock(mutex_);
    results_.push_front(std::move(result));
    if (results_.size() > keptResults)
        results_.pop_back();
}

std::shared_ptr<typst::Result> PageSource::find(std::size_t page, quint64 hash) const {
    const std::lock_guard lock(mutex_);
    for (const auto &result : results_)
        if (page < result->pages().size() && result->pages()[page].hash == hash)
            return result;
    return nullptr;
}

void PageSource::setVisible(std::size_t first, std::size_t last) {
    const std::lock_guard lock(mutex_);
    firstVisible_ = std::min(first, last);
    lastVisible_ = std::max(first, last);
}

bool PageSource::isVisible(std::size_t page) const {
    const std::lock_guard lock(mutex_);
    return page >= firstVisible_ && page <= lastVisible_;
}

PageImages::PageImages(std::shared_ptr<PageSource> source) : source_(std::move(source)) {}

QQuickImageResponse *PageImages::requestImageResponse(const QString &id,
                                                      const QSize &requestedSize) {
    const QStringList parts = id.split(QLatin1Char('/'));
    bool hashOk = false;
    bool pageOk = false;
    const quint64 hash = parts.value(0).toULongLong(&hashOk, 16);
    const auto page = static_cast<std::size_t>(parts.value(1).toULongLong(&pageOk));
    auto *response = new PageResponse(hashOk && pageOk ? source_->find(page, hash) : nullptr, page,
                                      requestedSize);
    // Higher priorities leave the pool's queue first.
    pool_.start(response, source_->isVisible(page) ? 1 : 0);
    return response;
}

} // namespace peertype::ui

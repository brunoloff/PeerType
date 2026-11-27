#pragma once

#include "typst/typst_world.hpp"

#include <QQuickAsyncImageProvider>
#include <QThreadPool>

#include <deque>
#include <memory>
#include <mutex>

namespace peertype::ui {

// The compile results whose pages the preview may still ask for. Shared between the
// workspace, which adds results, and the image provider's threads.
class PageSource {
  public:
    void add(std::shared_ptr<typst::Result> result);
    // The result showing a page with this hash at this index, if one is kept.
    [[nodiscard]] std::shared_ptr<typst::Result> find(std::size_t page, quint64 hash) const;

    // The pages the preview shows now, first to last; they are drawn before the others.
    void setVisible(std::size_t first, std::size_t last);
    [[nodiscard]] bool isVisible(std::size_t page) const;

  private:
    mutable std::mutex mutex_;
    std::size_t firstVisible_{0};
    std::size_t lastVisible_{0};
    std::deque<std::shared_ptr<typst::Result>> results_; // newest first
};

// image://pages/<hash>/<index>: a page rasterized at the size the preview asks for, off the
// interface thread, visible pages first.
class PageImages : public QQuickAsyncImageProvider {
  public:
    explicit PageImages(std::shared_ptr<PageSource> source);
    QQuickImageResponse *requestImageResponse(const QString &id,
                                              const QSize &requestedSize) override;

  private:
    std::shared_ptr<PageSource> source_;
    QThreadPool pool_;
};

} // namespace peertype::ui

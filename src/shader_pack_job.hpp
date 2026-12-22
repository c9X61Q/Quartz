#pragma once

#include "shader_pack.hpp"
#include <chrono>
#include <future>
#include <thread>

namespace Post {

// Only CPU work and child processes run here. A Game polls the result from its
// own event loop and creates QRhi resources on the render thread.
class PackJob {
    using Result=std::shared_ptr<const Pack>;
    std::future<Result> result;
    std::jthread worker;
public:
    explicit PackJob(QString path) {
        std::promise<Result> promise;
        result=promise.get_future();
        worker=std::jthread([path=std::move(path),promise=std::move(promise)](std::stop_token stop) mutable {
            try {promise.set_value(load(path,stop));}
            catch(...) {promise.set_exception(std::current_exception());}
        });
    }
    bool ready() const {return result.wait_for(std::chrono::seconds(0))==std::future_status::ready;}
    Result take() {return result.get();}
};

} // namespace Post

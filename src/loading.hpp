#pragma once
#include <atomic>
#include <future>
#include <thread>

// Loading jobs never own widgets or GPU resources. Results are adopted only
// after the future is ready, on the main thread.
template<class Result> class LoadingJob {
    std::future<Result> result;
    std::jthread thread;
public:
    std::atomic_int progress{-1};
    template<class Work> explicit LoadingJob(Work work) {
        std::packaged_task<Result(std::stop_token)> task([this,work=std::move(work)](std::stop_token stop) mutable {
            return work(stop,progress);
        });
        result=task.get_future();
        thread=std::jthread(std::move(task));
    }
    ~LoadingJob() {thread.request_stop();if(thread.joinable()) thread.join();}
    bool ready() const {return result.wait_for(std::chrono::seconds(0))==std::future_status::ready;}
    Result take() {return result.get();}
    void stop() {thread.request_stop();}
};

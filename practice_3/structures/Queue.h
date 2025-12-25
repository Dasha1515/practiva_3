#ifndef QUEUE_H
#define QUEUE_H

#include <queue>
#include <mutex>
#include <condition_variable>
#include <string>
#include <chrono>
#include <iostream>

using namespace std;

class RequestQueue {
private:
    queue<string> requests;
    mutable mutex queue_mutex;
    condition_variable queue_cv;
    bool stopped;
    size_t max_size;
    
public:
    RequestQueue(size_t max_size = 1000) : stopped(false), max_size(max_size) {}
    
    ~RequestQueue() {
        stop();
    }
    
    bool push(const string& request, int timeout_ms = 1000) {
        unique_lock<mutex> lock(queue_mutex);
        
        if (stopped) {
            return false;
        }
        
        if (max_size > 0 && requests.size() >= max_size) {
            if (timeout_ms > 0) {
                auto status = queue_cv.wait_for(lock, chrono::milliseconds(timeout_ms), 
                    [this]() { return requests.size() < max_size || stopped; });
                
                if (!status || stopped) {
                    return false;
                }
            } else {
                queue_cv.wait(lock, [this]() { return requests.size() < max_size || stopped; });
                
                if (stopped) {
                    return false;
                }
            }
        }
        
        requests.push(request);
        lock.unlock();
        queue_cv.notify_one();
        return true;
    }
    
    string pop(int timeout_ms = -1) {
        unique_lock<mutex> lock(queue_mutex);
        
        if (timeout_ms >= 0) {
            auto status = queue_cv.wait_for(lock, chrono::milliseconds(timeout_ms), 
                [this]() { return !requests.empty() || stopped; });
            
            if (!status || (stopped && requests.empty())) {
                return "";
            }
        } else {
            // БЕСКОНЕЧНОЕ ОЖИДАНИЕ если таймаут = -1
            queue_cv.wait(lock, [this]() { return !requests.empty() || stopped; });
            
            if (stopped && requests.empty()) {
                return "";
            }
        }
        
        string request = requests.front();
        requests.pop();
        lock.unlock();
        queue_cv.notify_one();
        return request;
    }
    
    void stop() {
        {
            lock_guard<mutex> lock(queue_mutex);
            if (stopped) return;
            stopped = true;
        }
        queue_cv.notify_all();
    }
    
    bool isStopped() const {
        lock_guard<mutex> lock(queue_mutex);
        return stopped;
    }
    
    size_t size() const {
        lock_guard<mutex> lock(queue_mutex);
        return requests.size();
    }
    
    bool empty() const {
        lock_guard<mutex> lock(queue_mutex);
        return requests.empty();
    }
    
    bool isRunning() const {
        lock_guard<mutex> lock(queue_mutex);
        return !stopped;
    }
};

#endif

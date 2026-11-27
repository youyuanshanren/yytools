#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <typeindex>
#include <typeinfo>
#include <utility>

namespace ipb {

class Sample
{
public:
    Sample() = default;

    template <class T>
    static Sample wrap(std::shared_ptr<const T> p)
    {
        Sample s;
        s.type_ = std::type_index(typeid(T));
        s.data_ = std::static_pointer_cast<const void>(std::move(p));
        return s;
    }

    template <class T>
    std::shared_ptr<const T> as() const
    {
        if (type_ != std::type_index(typeid(T))) {
            return nullptr;
        }
        return std::static_pointer_cast<const T>(data_);
    }

    const std::type_index& type() const { return type_; }

    const void* raw() const { return data_.get(); }

    long use_count() const { return data_.use_count(); }

    explicit operator bool() const { return static_cast<bool>(data_); }

    std::uint64_t seq = 0;
    std::chrono::steady_clock::time_point stamp{};

private:
    std::shared_ptr<const void> data_;
    std::type_index type_{typeid(void)};
};

template <class T, class... Args>
Sample make_sample(Args&&... args)
{
    return Sample::wrap<T>(std::make_shared<T>(std::forward<Args>(args)...));
}

}  // namespace ipb
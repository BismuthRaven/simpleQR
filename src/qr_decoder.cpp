#include "qr_decoder.h"

#include "quirc.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace
{
std::optional<std::string> decodeBuffer(const std::uint8_t* gray, int width, int height)
{
    quirc* qr = quirc_new();
    if (qr == nullptr || quirc_resize(qr, width, height) != 0)
    {
        if (qr != nullptr)
            quirc_destroy(qr);
        return std::nullopt;
    }

    int quircWidth = 0;
    int quircHeight = 0;
    std::uint8_t* image = quirc_begin(qr, &quircWidth, &quircHeight);
    if (image != nullptr)
    {
        std::copy(gray, gray + static_cast<std::size_t>(width) * height, image);
        quirc_end(qr);

        const int count = quirc_count(qr);
        for (int index = 0; index < count; ++index)
        {
            quirc_code code{};
            quirc_data data{};
            quirc_extract(qr, index, &code);
            if (quirc_decode(&code, &data) == QUIRC_SUCCESS)
            {
                std::string payload(
                    reinterpret_cast<const char*>(data.payload),
                    static_cast<std::size_t>(data.payload_len));
                quirc_destroy(qr);
                return payload;
            }
        }
    }

    quirc_destroy(qr);
    return std::nullopt;
}
}

std::optional<std::string> decodeQr(
    const std::uint8_t* gray,
    int width,
    int height)
{
    if (gray == nullptr || width <= 0 || height <= 0)
        return std::nullopt;

    auto normal = decodeBuffer(gray, width, height);
    if (normal)
        return normal;

    if (static_cast<std::size_t>(width) * static_cast<std::size_t>(height) > 50u * 1000u * 1000u)
        return std::nullopt;

    std::vector<std::uint8_t> inverted(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (std::size_t index = 0; index < inverted.size(); ++index)
        inverted[index] = static_cast<std::uint8_t>(255u - gray[index]);

    return decodeBuffer(inverted.data(), width, height);
}

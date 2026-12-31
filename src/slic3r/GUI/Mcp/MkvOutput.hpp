#pragma once

#include "MkvWriter.hpp"
#include "RecordingSink.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace Slic3r { namespace GUI { namespace Mcp {

// Encoded frames go to the Matroska file.
class MkvOutput final : public SinkOutput
{
public:
    bool open(const std::string& path, int width, int height, double fps, std::string& err) { return m_writer.open(path, width, height, fps, err); }
    bool write(int64_t ms, const std::vector<uint8_t>& jpeg, std::string& err) override
    {
        return m_writer.add_frame(ms, jpeg.data(), jpeg.size(), err);
    }
    bool     close(int64_t end_ms, std::string& err) override { return m_writer.close(end_ms, err); }
    uint64_t bytes() const override { return m_writer.bytes_written(); }

private:
    MkvWriter m_writer;
};

}}} // namespace Slic3r::GUI::Mcp

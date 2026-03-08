#include "LoadedFile.h"

#include "globals.h"
#include "utils/logger.h"
#include "utils/utils.h"

#include <coreinit/memdefaultheap.h>

#include <fcntl.h>
#include <malloc.h>
#include <unistd.h>

#include <algorithm>
#include <utility>

namespace WUMSLoader::Utils {

namespace {
class ScopedFileDescriptor {
public:
    explicit ScopedFileDescriptor(const int fd) : mFD(fd) {}
    ~ScopedFileDescriptor() {
        if (mFD >= 0) {
            ::close(mFD);
        }
    }

    ScopedFileDescriptor(const ScopedFileDescriptor &) = delete;
    ScopedFileDescriptor &operator=(const ScopedFileDescriptor &) = delete;

    [[nodiscard]] bool isValid() const {
        return mFD >= 0;
    }
    [[nodiscard]] int get() const {
        return mFD;
    }

private:
    int mFD = -1;
};
} // namespace

LoadedFile::LoadedFile(uint8_t *buffer, uint32_t size) : mBuffer(buffer), mSize(size) {
}

LoadedFile::~LoadedFile() {
    if (mBuffer) {
        memset(mBuffer, 0, ROUNDUP(static_cast<int>(mSize), 0x40));
        MEMFreeToDefaultHeap(mBuffer);
    }
}

LoadedFile::LoadedFile(LoadedFile &&other) noexcept : mBuffer(std::exchange(other.mBuffer, nullptr)),
                                                      mSize(std::exchange(other.mSize, 0)) {}

LoadedFile &LoadedFile::operator=(LoadedFile &&other) noexcept {
    if (this != &other) {
        if (mBuffer) {
            memset(mBuffer, 0, ROUNDUP(static_cast<int>(mSize), 0x40));
            MEMFreeToDefaultHeap(mBuffer);
        }
        mBuffer = std::exchange(other.mBuffer, nullptr);
        mSize   = std::exchange(other.mSize, 0);
    }
    return *this;
}

uint8_t *LoadedFile::data() {
    return mBuffer;
}

const uint8_t *LoadedFile::data() const {
    return mBuffer;
}

uint32_t LoadedFile::size() const {
    return mSize;
}

std::optional<LoadedFile> LoadFileToMem(const std::string &filepath) {
    PROFILE_FUNCTION();
    const ScopedFileDescriptor fd(open(filepath.c_str(), O_RDONLY));
    if (!fd.isValid()) {
        return std::nullopt;
    }

    const off_t rawSize = lseek(fd.get(), 0, SEEK_END);
    if (rawSize <= 0) {
        return std::nullopt;
    }

    const auto filesize = static_cast<uint32_t>(rawSize);
    lseek(fd.get(), 0, SEEK_SET);

    auto *buffer = static_cast<uint8_t *>(MEMAllocFromDefaultHeapEx(ROUNDUP(static_cast<int>(filesize), 0x40), 0x40));
    if (buffer == nullptr) {
        return std::nullopt;
    }

    LoadedFile file(buffer, filesize);

    uint32_t done = 0;
    while (done < filesize) {
        constexpr uint32_t blockSize = 0x20000;
        uint32_t bytesToRead         = std::min(blockSize, filesize - done);

        const ssize_t readBytes = read(fd.get(), file.data() + done, bytesToRead);

        if (readBytes <= 0) {
            break;
        }
        done += static_cast<uint32_t>(readBytes);
    }

    if (done != filesize) {
        return std::nullopt;
    }

    return file;
}

} // namespace WUMSLoader::Utils
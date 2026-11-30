/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "VideoCache.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/media/VideoReader.h"
#include "Diagnostics.h"

#include <atomic>
#include <cstring>
#include <log.h>

// #define VIDEO_EXTRALOGGING

// The cache is shared between the reader and its decode thread, so that a thread still finishing a slow decode
// after the reader has gone away writes into memory that is still alive rather than into a deleted reader.
struct CVRCache {
    std::map<long, wxImage> cache;
    std::mutex access;
    long lengthMS = 0;
    bool done = false;

    bool HasFrame(long millisecond) {
        std::unique_lock<std::mutex> locker(access);
        return cache.find(millisecond) != cache.end();
    }
    bool Find(long millisecond, wxImage& image) {
        std::unique_lock<std::mutex> locker(access);
        auto it = cache.find(millisecond);
        if (it == cache.end()) return false;
        image = it->second.Copy();
        return true;
    }
    void CacheImage(long millisecond, const wxImage& image) {
        std::unique_lock<std::mutex> locker(access);
        if (cache.find(millisecond) == cache.end()) {
#ifdef VIDEO_EXTRALOGGING
            spdlog::debug("Cached image for time {}.", millisecond);
#endif
            cache[millisecond] = image.Copy();
        }
    }
    void PurgeCachePriorTo(long start) {
        std::unique_lock<std::mutex> locker(access);
        cache.erase(cache.begin(), cache.lower_bound(start));
    }
    void SetLengthMS(long length) {
        std::unique_lock<std::mutex> locker(access);
        lengthMS = length;
    }
    long GetLengthMS() {
        std::unique_lock<std::mutex> locker(access);
        return lengthMS;
    }
    void Done() {
        std::unique_lock<std::mutex> locker(access);
        done = true;
    }
    void Clear() {
        std::unique_lock<std::mutex> locker(access);
        cache.clear();
    }
};

class CVRThread : public wxThread {
    std::string _videoFile;
    long _currentStart;
    int _maxFrames;
    std::mutex _access;
    wxSize _size;
    std::atomic<bool> _stop;
    std::atomic<bool> _running;
    VideoReader* _videoReader;
    int _frameMS;
    std::shared_ptr<CVRCache> _cvr;
    std::condition_variable _signal;

    long GetCurrentStart() {
        std::unique_lock<std::mutex> locker(_access);
        return _currentStart;
    }

public:
    CVRThread(std::shared_ptr<CVRCache> cvr, int maxFrames, const std::string& videoFile, long startMillisecond, int frameMS, const wxSize& size, bool keepAspectRatio) {
        _cvr = cvr;
        _maxFrames = maxFrames;
        _videoFile = videoFile;
        _currentStart = startMillisecond;
        _size = size;
        _frameMS = frameMS;
        _stop = false;
        _running = false;
        _videoReader = new VideoReader(_videoFile, size.GetWidth(), size.GetHeight(), keepAspectRatio);

        if (_videoReader != nullptr && _videoReader->IsValid()) {
            _cvr->SetLengthMS(_videoReader->GetLengthMS());
            if (Run() != wxTHREAD_NO_ERROR) {
                spdlog::error("Failed to start video reading thread for {} ({}x{})", _videoFile, size.GetWidth(), size.GetHeight());
                delete _videoReader;
                _videoReader = nullptr;
            }
        } else {
            spdlog::error("Video reading thread not started for {} ({}x{}) because video could not be opened.", _videoFile, size.GetWidth(), size.GetHeight());

            if (_videoReader != nullptr) {
                delete _videoReader;
                _videoReader = nullptr;
            }
        }
    }
    virtual ~CVRThread() {

        if (_running && !_stop) {
            spdlog::debug("Asking video reading thread {} ({}x{}) to stop", _videoFile, _size.GetWidth(), _size.GetHeight());
            std::unique_lock<std::mutex> mutLock(_access);
            _stop = true;
            _signal.notify_all();
        }

        // now wait for exit
        while (_running) {
            wxMilliSleep(1);
        }

        spdlog::debug("Video reading thread {} ({}x{}) has stopped.", _videoFile, _size.GetWidth(), _size.GetHeight());

        if (_videoReader != nullptr) {
            delete _videoReader;
            _videoReader = nullptr;
        }
    }
    bool IsOk() {
        return _videoReader != nullptr;
    }
    void Stop() {

        spdlog::debug("Asking video reading thread {} ({}x{}) to stop", _videoFile, _size.GetWidth(), _size.GetHeight());
        std::unique_lock<std::mutex> mutLock(_access);
        _stop = true;
        _signal.notify_all();
    }

    virtual void* Entry() override {
        Diagnostics::ThreadName threadName("video cache");
        _running = true;


        spdlog::debug("Video reading thread {} ({}x{}) started", _videoFile, _size.GetWidth(), _size.GetHeight());

        long lastStart = -1;

        while (!_stop) {
            long currentStart = GetCurrentStart();
            if (lastStart != currentStart) {
                _cvr->PurgeCachePriorTo(currentStart);

                lastStart = currentStart;
#ifdef VIDEO_EXTRALOGGING
                long end = std::min((long)currentStart + _maxFrames * _frameMS, (long)_videoReader->GetLengthMS());
                spdlog::debug("Video reading thread {} ({}x{}) filling cache {}-{}", _videoFile, _size.GetWidth(), _size.GetHeight(), currentStart, end);
#endif

                // we need to refill the cache
                for (long i = currentStart; i < currentStart + _maxFrames * _frameMS && !_stop; i += _frameMS) {
                    if (!_cvr->HasFrame(i)) {
                        wxStopWatch sw;

                        //_videoReader->Seek(i);
                        _cvr->CacheImage(i, CachedVideoReader::CreateImageFromFrame(_videoReader->GetNextFrame(i), _size));

                        if (sw.Time() > _frameMS) {
                            spdlog::warn("Video reading thread {} ({}x{}) took more than {}ms to decode frame {}ms.", _videoFile, _size.GetWidth(), _size.GetHeight(), _frameMS, i);
                        }

                        // if we have fallen behind ... jump ahead - this will cause blank frames
                        long s = GetCurrentStart();
                        if (s > i + _frameMS) {
                            spdlog::warn("Video reading thread {} ({}x{}) has fallen behind ... jumping ahead ... video will go black.", _videoFile, _size.GetWidth(), _size.GetHeight());
                            i = s + 3 * _frameMS;
                        }
                    }
                }
            } else {
#ifdef VIDEO_EXTRALOGGING
                spdlog::debug("Video reading thread {} ({}x{}) waiting for start time to change.", _videoFile, _size.GetWidth(), _size.GetHeight());
#endif
                // Wait with a predicate checked under the lock: a stop or new start that arrived between
                // reading the start time and waiting would otherwise be missed and the thread would hang.
                std::unique_lock<std::mutex> accessLock(_access);
                _signal.wait(accessLock, [&]() { return _stop || _currentStart != lastStart; });
#ifdef VIDEO_EXTRALOGGING
                spdlog::debug("Video reading thread {} ({}x{}) start time changed.", _videoFile, _size.GetWidth(), _size.GetHeight());
#endif
            }
        }

        if (_videoReader != nullptr) {
            delete _videoReader;
            _videoReader = nullptr;
        }

        _cvr->Done();
        _running = false;

        spdlog::debug("Video reading thread {} ({}x{}) stopped", _videoFile, _size.GetWidth(), _size.GetHeight());

        return nullptr;
    }
    void SetNewStart(int newStart) {
        std::unique_lock<std::mutex> mutLock(_access);
        _currentStart = newStart;
        _signal.notify_all();
    }
};

void CachedVideoReader::Done() {
    _shared->Done();
}

CachedVideoReader::~CachedVideoReader() {
    if (_thread != nullptr) {
#ifdef VIDEO_EXTRALOGGING
        spdlog::debug("Cached Video Reader destructor asking thread to stop. {}", _videoFile);
#endif
        // The thread deletes itself once it stops. It holds its own reference to the cache, so there is no need
        // to wait for it here (which would stall the frame timer while it finishes decoding a frame).
        _thread->Stop();
        _thread = nullptr;
    }

    _shared->Clear();
}

#define TIMEOUT(a) a / 2

void CachedVideoReader::CacheImage(long millisecond, const wxImage& image) {
    _shared->CacheImage(millisecond, image);
}

void CachedVideoReader::SetLengthMS(long lengthMS) {
    _shared->SetLengthMS(lengthMS);
}

long CachedVideoReader::GetLengthMS() const {
    return _shared->GetLengthMS();
}

wxImage CachedVideoReader::GetNextFrame(long ms) {
 

    if (_thread == nullptr || ms > _shared->GetLengthMS()) {
        return wxImage(_size);
    }

    // round ms to frame boundary
    ms = ms / _frameTime * _frameTime;

    _thread->SetNewStart(ms);

    wxImage cached;
    if (_shared->Find(ms, cached)) {
        return cached;
    }

    {
        spdlog::debug("Video {} ({}x{}) tried to get frame {} from cache but it wasnt there ... give it a bit of time.", _videoFile, _size.GetWidth(), _size.GetHeight(), ms);

        // give it a bit of time ... say half a frame
        int i = 0;
        while (i < _frameTime / 2) {
            wxMilliSleep(2);
            i += 2;

            if (_shared->Find(ms, cached)) {
                return cached;
            }
        }
    }

    spdlog::debug("Video {} ({}x{}) tried to get frame {} from cache but it wasnt there :(", _videoFile, _size.GetWidth(), _size.GetHeight(), ms);
    return wxImage(_size);
}

wxImage CachedVideoReader::CreateImageFromFrame(VideoFrame* frame, const wxSize& size) {
    // the reader is created for packed RGB frames; anything else would be misread as RGB (or overrun the buffer)
    if (frame != nullptr && frame->data != nullptr && frame->format != VideoPixelFormat::RGB24) {
        spdlog::warn("Video frame in an unsupported pixel format {}.", (int)frame->format);
        return wxImage(size.x, size.y, true);
    }
    if (frame != nullptr && frame->data != nullptr && frame->width > 0 && frame->height > 0) {
        const int rowBytes = frame->width * 3;
        if (frame->linesize == rowBytes) {
            wxImage img(frame->width, frame->height, frame->data, true);
            img.SetType(wxBitmapType::wxBITMAP_TYPE_BMP);
            return img;
        }
        if (frame->linesize < rowBytes) {
            spdlog::warn("Video frame row length {} is shorter than its width {}.", frame->linesize, frame->width);
            return wxImage(size.x, size.y, true);
        }
        // rows are padded - copy them into a tightly packed image
        wxImage img(frame->width, frame->height, false);
        unsigned char* dst = img.GetData();
        for (int y = 0; y < frame->height; ++y) {
            memcpy(dst + (size_t)y * rowBytes, frame->data + (size_t)y * frame->linesize, rowBytes);
        }
        img.SetType(wxBitmapType::wxBITMAP_TYPE_BMP);
        return img;
    } else {
        wxImage img(size.x, size.y, true);
        return img;
    }
}

wxImage CachedVideoReader::FadeImage(const wxImage& image, int brightness) {
    unsigned char btable[256];

    if (image.IsOk() && brightness == 100) {
        // nothing to fade: wxImage is reference counted so this avoids copying the frame (callers that
        // keep the image, like PlayerWindow::SetImage, take their own copy)
        return image;
    }

    wxImage faded;

    if (!image.IsOk() || brightness == 0) {
        // create a blank image if it is invalid or faded to black
        faded.Create(image.GetWidth(), image.GetHeight());
    } else {
        faded = image.Copy();
        if (brightness != 100) {
            for (int i = 0; i < 256; i++) {
                btable[i] = i * brightness / 100;
            }

            unsigned char* pdata = faded.GetData();

            for (int i = 0; i < faded.GetWidth() * faded.GetHeight() * 3; i++) {
                *(pdata + i) = btable[*(pdata + i)];
            }
        }
    }

    return faded;
}

bool CachedVideoReader::HasFrame(long millisecond) {
    return _shared->HasFrame(millisecond);
}

#define CALCCACHESIZE(a) 5 * 1000 / a
void CachedVideoReader::PurgeCachePriorTo(long start) {
    _shared->PurgeCachePriorTo(start);
}

CachedVideoReader::CachedVideoReader(const std::string& videoFile, long startMillisecond, int frameTime, const wxSize& size, bool keepAspectRatio) {
    _shared = std::make_shared<CVRCache>();
    if (frameTime <= 0) frameTime = 50;
    _maxItems = CALCCACHESIZE(frameTime);
    _frameTime = frameTime;
    _videoFile = FixFile("", videoFile);
    _size = size;
    _thread = new CVRThread(_shared, _maxItems, _videoFile, startMillisecond, _frameTime, _size, keepAspectRatio);
    if (!_thread->IsOk()) {
        delete _thread;
        _thread = nullptr;
    }
}

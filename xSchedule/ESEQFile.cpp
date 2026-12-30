/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ESEQFile.h"
#include "PlayList/FseqCheck.h"
#include <wx/file.h>
#include <wx/filename.h>

#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"

#include <log.h>

ESEQFile::ESEQFile()
{
    _offset = 0;
    _channelsPerFrame = 0;
    _filename = "";
    _frames = 0;
    _fh = nullptr;
    _frameBuffer = nullptr;
    _frame0Offset = 0;
    _ok = false;
    _fseq = nullptr;
}

ESEQFile::ESEQFile(const std::string& filename)
{
    _offset = 0;
    _channelsPerFrame = 0;
    _filename = FixFile("", filename);
    _frames = 0;
    _fh = nullptr;
    _frameBuffer = nullptr;
    _frame0Offset = 0;
    _ok = true;
    _fseq = nullptr;
    Load(_filename);
}

ESEQFile::~ESEQFile()
{
    Close();
}


void ESEQFile::Close()
{
    if (_fseq != nullptr)
    {
        delete _fseq;
        _fseq = nullptr;
    }

    if (_fh != nullptr)
    {
        _fh->Close();
        delete _fh;
        _fh = nullptr;
    }

    if (_frameBuffer != nullptr)
    {
        free(_frameBuffer);
        _frameBuffer = nullptr;
    }

    spdlog::info("ESEQ file {} closed.", _filename);
    _ok = false;
}

int ESEQFile::ReadInt16(wxFile* fh)
{
    uint8_t lsb;
    fh->Read(&lsb, sizeof(lsb));
    uint8_t msb;
    fh->Read(&msb, sizeof(msb));
    return (((int)msb) << 8) + lsb;
}

int ESEQFile::ReadInt32(wxFile* fh)
{
    uint8_t lsb;
    fh->Read(&lsb, sizeof(lsb));
    uint8_t lsb1;
    fh->Read(&lsb1, sizeof(lsb1));
    uint8_t lsb2;
    fh->Read(&lsb2, sizeof(lsb2));
    uint8_t msb;
    fh->Read(&msb, sizeof(msb));
    return (((int)msb) << 24) + (((int)lsb2) << 16) + (((int)lsb1) << 8) + lsb;
}

void ESEQFile::Load(const std::string& filename)
{
    Close();

    _fseq = nullptr;
    _filename = FixFile("", filename);
    _fh = new wxFile(_filename);

    if (_fh->IsOpened())
    {
        char tag[5];
        memset(tag, 0x00, sizeof(tag));
        _fh->Read(tag, sizeof(tag)-1);
        if (std::string(tag) == "ESEQ")
        {
            _frame0Offset = 20;
            ReadInt32(_fh); // models count ... should be 1
            _channelsPerFrame = ReadInt32(_fh);
            _offset = ReadInt32(_fh);
            _modelSize = ReadInt32(_fh); // model size
            //_frames = ReadInt32(_fh);

            wxFileName fn(_filename);
            const size_t fileSize = (size_t)fn.GetSize().ToULong();
            // ReadInt32 returns an int, so anything over 2GB channels shows up as negative/huge
            if (_channelsPerFrame == 0 || _channelsPerFrame > 0x7FFFFFFF || _offset == 0 || _offset > 0x7FFFFFFF || fileSize < _frame0Offset) {
                spdlog::error("ESEQ file {} header is not valid: offset {} channels {}.", _filename, _offset, _channelsPerFrame);
                Close();
                return;
            }
            // never blend more than a frame holds
            if (_modelSize == 0 || _modelSize > _channelsPerFrame) {
                _modelSize = _channelsPerFrame;
            }
            _frameBuffer = (uint8_t*)calloc(_channelsPerFrame, 1);
            _frames = (fileSize - _frame0Offset) / _channelsPerFrame;

            _ok = true;
            spdlog::info("ESEQ file {} opened offset {} channels {} frames {}.", _filename, _offset, _channelsPerFrame, _frames);
        }
        else if (std::string(tag) == "PSEQ")
        {
            Close();
            const FseqCheck check = FseqCheck::File(filename);
            if (check.IsCut()) {
                spdlog::error("ESEQ file {}: {}", _filename, check.Describe());
            }
            // without one whole frame there is nothing to play; in one that is not compressed, a damaged header may ask for a huge one
            _fseq = check.hasFrame ? FSEQFile::openFSEQFile(filename) : nullptr;
            if (_fseq == nullptr || _fseq->getChannelCount() == 0) {
                spdlog::error("ESEQ file {} could not be read as an FSEQ file.", _filename);
                Close();
                return;
            }
            _frame0Offset = 20;
            _channelsPerFrame = _fseq->getChannelCount();
            _modelSize = _channelsPerFrame;
            _frameBuffer = (uint8_t*)calloc(_channelsPerFrame, 1);
            _frames = _fseq->getNumFrames();
            _offset = 1;
            if (_fseq->getVersionMajor() == 2)
            {
                auto v2 = dynamic_cast<V2FSEQFile*>(_fseq);
                if (v2 != nullptr && !v2->m_sparseRanges.empty()) {
                    _offset = v2->m_sparseRanges.front().first + 1;
                }
            }
            _ok = true;
            spdlog::info("ESEQ file {} opened V{} offset {} channels {} frames {}.", _filename, _fseq->getVersionMajor(), _offset, _channelsPerFrame, _frames);
        }
        else
        {
            spdlog::error("ESEQ file {} format does not look valid.", _filename);
            Close();
        }
    }
    else
    {
        spdlog::error("ESEQ file {} could not be opened.", _filename);
        Close();
    }
}

void ESEQFile::ReadData(uint8_t* buffer, size_t buffersize, size_t frame, APPLYMETHOD applyMethod)
{
    if (frame >= _frames) return; // cant read past end of file
    if (_frameBuffer == nullptr || _offset == 0) return;

    if (_fseq != nullptr) {
        FSEQFile::FrameData* fd = _fseq->getFrame(frame);
        if (fd == nullptr) return;
        memcpy(_frameBuffer, fd->GetData(), std::min(_channelsPerFrame, (size_t)fd->GetSize()));
        delete fd;
    } else {
        if (_fh == nullptr) return;
        if (_fh->Tell() != (wxFileOffset)(_frame0Offset + _channelsPerFrame * frame)) {
            // we need to seek to our frame
            _fh->Seek(_frame0Offset + _channelsPerFrame * frame, wxFromStart);
        }

        // read in the frame from disk
        _fh->Read(_frameBuffer, _channelsPerFrame);
    }

    Blend(buffer, buffersize, _frameBuffer, _modelSize, applyMethod, _offset - 1);
}

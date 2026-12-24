//#include "KDpch.h"
//#include "XAudioEngine.h"
//#include "Kaidel/Core/Application.h"
//#include "Kaidel/Events/AudioEvent.h"
//#include "AudioSourceCallback.h"
//
//#include "WindowsAudioClip.h"
//#include "WindowsAudioBus.h"
//#include "Kaidel/Audio/AudioDecoder.h"
//
//#include <xaudio2.h>
//#include <minimp3.h>
//#include <minimp3_ex.h>
//#include "dr_wav.h"
//
//
//#define MAKE_CHUNK_TYPE(a,b,c,d) (uint32_t)((uint32_t)a << 24) + (uint32_t)((uint32_t)b << 16) + (uint32_t)((uint32_t)c << 8) + (uint32_t)((uint32_t)d << 0)
//
//namespace Kaidel {
//	namespace Utils {
//		static uint8_t ReadU8(std::ifstream& file) {
//			uint8_t data = 0;
//			file.read((char*)&data, sizeof(uint8_t));
//			return (uint8_t)data;
//		}
//
//		static int Read16LE(std::ifstream& file)
//		{
//			int z = ReadU8(file);
//			return z + (ReadU8(file) << 8);
//		}
//		static uint32_t ReadU32LE(std::ifstream& file)
//		{
//			uint32_t z = Read16LE(file);
//			z += (uint32_t)Read16LE(file) << 16;
//			return z;
//		}
//
//		static int Read16BE(std::ifstream& file)
//		{
//			int z = ReadU8(file);
//			return (z << 8) + ReadU8(file);
//		}
//		static uint32_t ReadU32BE(std::ifstream& file)
//		{
//			uint32_t z = Read16BE(file);
//			return (z << 16) + Read16BE(file);
//		}
//
//		static void LoadWaveFile(const std::string& path, WAVEFORMATEX& wfx, uint8_t*& data, uint64_t& size) 
//		{
//			ZeroMemory(&wfx, sizeof(wfx));
//
//			drwav wav;
//
//			drwav_init_file(&wav, path.c_str(), nullptr);
//
//			wfx.wFormatTag = WAVE_FORMAT_PCM;
//			wfx.nChannels = (WORD)wav.channels;
//			wfx.nSamplesPerSec = wav.sampleRate;
//			wfx.wBitsPerSample = 16;
//			wfx.nBlockAlign = wfx.nChannels * (wfx.wBitsPerSample / 8);
//			wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
//			wfx.cbSize = 0;
//
//			// Calculate PCM buffer size.
//			uint64_t totalFrames = wav.totalPCMFrameCount;
//			size = totalFrames * wfx.nBlockAlign;
//
//			data = new uint8_t[size];
//
//			// Read PCM data.
//			drwav_uint64 framesRead = drwav_read_pcm_frames_s16(
//				&wav,
//				totalFrames,
//				reinterpret_cast<drwav_int16*>(data)
//			);
//
//			drwav_uninit(&wav);
//		}
//
//		static std::vector<uint8_t> ReadFile(const FileSystem::path& filePath) {
//			std::ifstream file(filePath, std::ios::binary | std::ios::in);
//			std::vector<uint8_t> res;
//			KD_CORE_ASSERT(file, "Could not read from file");
//			file.seekg(0, std::ios::end);
//			uint64_t size = file.tellg();
//			KD_CORE_ASSERT(size != -1, "Could not read from file");
//
//			res.resize(size);
//
//			file.seekg(std::ios::beg);
//
//			char* data = (char*)&res[0];
//			file.read(data, size);
//			return res;
//		}
//
//		static void LoadMP3File(const std::string& file, WAVEFORMATEX& wfx, uint8_t*& data, uint64_t& size) 
//		{
//			//mp3dec_t* decoder = new mp3dec_t;
//			//
//			//mp3dec_init(decoder);
//			//
//			//mp3dec_file_info_t info;
//			//KD_CORE_ASSERT(mp3dec_load(decoder, file.c_str(), &info, nullptr, nullptr) == 0);
//			
//			auto buf = ReadFile(file);
//
//			AudioDecoder dec(buf.data(), buf.size(), AudioDecoderType::Mp3);
//			
//			ZeroMemory(&wfx, sizeof(wfx));
//
//			std::vector<PCM> pcm(dec.BufferLengthForNFrames(-1));
//
//			dec.DecodeNFrames(pcm.data(), -1);
//
//			wfx.wFormatTag = WAVE_FORMAT_PCM;
//			wfx.nChannels = dec.GetInfo().Channels;
//			wfx.nSamplesPerSec = dec.GetInfo().SampleRate;
//			wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nChannels * sizeof(int16_t);
//			wfx.nBlockAlign = wfx.nChannels * sizeof(int16_t);
//			wfx.wBitsPerSample = 16;
//
//			size = dec.BufferLengthForNFrames(-1) * sizeof(int16_t);
//			data = new uint8_t[size];
//			std::memcpy(data, pcm.data(), size);
//
//			//delete decoder;
//		}
//
//		/*
//		#include <mpg123.h>  
//#include <xaudio2.h>  
//#include <iostream>  
//#include <fstream>  
//#include <vector>  
//#include <thread>  
//#include <atomic>  
//
//// Audio streaming class  
//class MP3AudioStream {  
//public:  
//    MP3AudioStream(const std::string& filename)  
//        : m_running(true), m_position(0), m_filename(filename)   
//    {  
//        mpg123_init();  
//        m_mh = mpg123_new(NULL, NULL);  
//        if (m_mh == NULL || mpg123_open(m_mh, filename.c_str()) != MPG123_OK) {  
//            std::cerr << "Failed to open MP3 file." << std::endl;  
//            throw std::runtime_error("MP3 file initialization failed");  
//        }  
//
//        mpg123_getformat(m_mh, &m_waveFormat.nRate, &m_waveFormat.nChannels, &m_waveFormat.wFormatTag);  
//        m_waveFormat.wBitsPerSample = 16;  
//        m_waveFormat.nBlockAlign = m_waveFormat.nChannels * (m_waveFormat.wBitsPerSample / 8);  
//        m_waveFormat.nAvgBytesPerSec = m_waveFormat.nRate * m_waveFormat.nBlockAlign;  
//        
//        // Start the streaming thread  
//        m_streamThread = std::thread(&MP3AudioStream::StreamAudio, this);  
//    }  
//
//    ~MP3AudioStream() {  
//        m_running = false; // Signal the thread to stop  
//        if (m_streamThread.joinable()) {  
//            m_streamThread.join();  
//        }  
//        mpg123_close(m_mh);  
//        mpg123_delete(m_mh);  
//        mpg123_exit();  
//    }  
//
//    void StreamAudio() {  
//        while (m_running) {  
//            if (m_position >= BUFFER_COUNT) {  
//                std::this_thread::sleep_for(std::chrono::milliseconds(10)); // Avoid busy-wait  
//                continue;  
//            }  
//
//            BYTE audioBuffer[BUFFER_SIZE];  
//            size_t done;  
//            int ret = mpg123_read(m_mh, audioBuffer, BUFFER_SIZE, &done);  
//            if (ret == MPG123_OK || ret == MPG123_DONE) {  
//                // Submit buffer to XAudio2 (assumes pSourceVoice and your setup exists)  
//                XAUDIO2_BUFFER buffer = {};  
//                buffer.AudioBytes = static_cast<UINT32>(done);  
//                buffer.pAudioData = audioBuffer;  
//                buffer.Flags = XAUDIO2_END_OF_STREAM; // Or manage this flag based on your logic  
//                pSourceVoice->SubmitSourceBuffer(&buffer);  
//                m_position++;  
//            } else {  
//                if (ret == MPG123_DONE) {  
//                    // Handle end of stream (stop or loop)  
//                    m_running = false;  
//                }  
//            }  
//        }  
//    }  
//
//private:  
//    static const int BUFFER_SIZE = 32768;  // Size of audio buffer (32 KB)  
//    static const int BUFFER_COUNT = 4;      // Number of buffers to queue  
//    std::atomic<bool> m_running;  
//    size_t m_position;  
//    std::string m_filename;  
//    mpg123_handle *m_mh;  
//    WAVEFORMATEX m_waveFormat;  
//    std::thread m_streamThread;  
//};  
//
//// Usage example  
//int main() {  
//    IXAudio2* pXAudio2;  
//    IXAudio2MasteringVoice* pMasterVoice;  
//
//    HRESULT hr = XAudio2Create(&pXAudio2);  
//    if (SUCCEEDED(hr)) {  
//        pXAudio2->CreateMasteringVoice(&pMasterVoice);  
//        
//        // Create the streaming audio object  
//        try {  
//            MP3AudioStream mp3Stream("example.mp3");  
//            // The streaming will happen in the background  
//
//            // Simulate game loop or main thread processing  
//            while (mp3Stream.IsPlaying()) {  
//                std::this_thread::sleep_for(std::chrono::milliseconds(100));  
//            }  
//        } catch (const std::exception& e) {  
//            std::cerr << "Error: " << e.what() << std::endl;  
//        }  
//    }  
//
//    // Clean-up  
//    if (pMasterVoice) pMasterVoice->DestroyVoice();  
//    if (pXAudio2) pXAudio2->Release();  
//
//    return 0;  
//}
//*/
//	}
//
//	struct XAudioEngineData {
//		IXAudio2* AudioEngine = nullptr;
//		IXAudio2MasteringVoice* OutputDevice = nullptr;
//	}* s_XAudioEngineData;
//
//    void XAudioEngine::Init()
//    {
//		s_XAudioEngineData = new XAudioEngineData;
//		KD_CORE_ASSERT(XAudio2Create(&s_XAudioEngineData->AudioEngine, 0, XAUDIO2_USE_DEFAULT_PROCESSOR) == S_OK);
//		s_XAudioEngineData->AudioEngine->CreateMasteringVoice(&s_XAudioEngineData->OutputDevice);
//    }
//
//	void XAudioEngine::Shutdown()
//    {
//		s_XAudioEngineData->OutputDevice->DestroyVoice();
//		delete s_XAudioEngineData->AudioEngine;
//    }
//
//	void XAudioEngine::CreateAudioSource(Ref<AudioClip> audio, const std::string& path)
//	{
//		auto extension = FileSystem::path(path).extension();
//
//		Ref<WindowsAudioClip> output = DynamicPointerCast<WindowsAudioClip>(audio);
//
//		if (extension == ".wav") {
//			Utils::LoadWaveFile(path, output->m_Format, output->m_BufferData, output->m_BufferSize);
//		}
//		else if (extension == ".mp3")
//		{
//			Utils::LoadMP3File(path, output->m_Format, output->m_BufferData,output->m_BufferSize);
//		}
//
//		output->m_EventsCallback = new AudioSourceCallback(output);
//
//		KD_CORE_ASSERT(
//			s_XAudioEngineData->AudioEngine->CreateSourceVoice(
//				&output->m_SourceVoice, &output->m_Format, 0,
//				XAUDIO2_DEFAULT_FREQ_RATIO, output->m_EventsCallback, 
//				NULL, NULL) 
//		== S_OK);
//		
//		output->m_SourceVoice->SetVolume(1.0f);
//
//		output->m_AudioFormat.SamplesPerSecond = output->m_Format.nSamplesPerSec;
//		output->m_AudioFormat.ChannelCount = output->m_Format.nChannels;
//		output->m_AudioFormat.Length = (float)output->m_BufferSize / output->m_Format.nAvgBytesPerSec;
//	}
//
//	Kaidel::Ref<Kaidel::AudioBus> XAudioEngine::CreateAudioBus()
//	{
//		Ref<WindowsAudioBus> bus = CreateRef<WindowsAudioBus>();
//		s_XAudioEngineData->AudioEngine->CreateSubmixVoice(&bus->Voice, 2, 44100, 0, 0);
//
//		return bus;
//	}
//
//	//bool XAudioEngine::IsPlaying(Ref<AudioClip> source)
//	//{
//	//	XAUDIO2_VOICE_STATE state;
//	//	source->m_SourceVoice->GetState(&state, 0);
//	//	return state.BuffersQueued != 0;
//	//}
//}

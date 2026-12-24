#pragma once

#include "Kaidel/Core/Base.h"

#include "Kaidel/Core/Window.h"
#include "Kaidel/Core/LayerStack.h"
#include "Kaidel/Events/Event.h"
#include "Kaidel/Events/AudioEvent.h"

#include "Kaidel/ImGui/ImGuiLayer.h"

int main(int argc, char** argv);

namespace Kaidel {
	
	class RendererSettingsChangedEvent;

	struct ApplicationCommandLineArgs
	{
		int Count = 0;
		char** Args = nullptr;

		const char* operator[](int index) const
		{
			KD_CORE_ASSERT(index < Count);
			return Args[index];
		}
	};
	struct ApplicationSpecification {
		std::string Name = "Kaidel Application";
		std::string WorkingDirectory;
		ApplicationCommandLineArgs CommandLineArgs;
	};
	class Application
	{
	public:
		Application(const ApplicationSpecification& spec);
		virtual ~Application();

		void OnEvent(Event& e);

		void PushLayer(Layer* layer);
		void PushOverlay(Layer* layer);

		Window& GetWindow() { return *m_Window; }

		void Close();


		template<typename T,typename ...Args>
		void PublishEvent(Args&&... args) {
			T event{ std::forward<Args>(args)... };
			OnEvent(event);
		}


		ImGuiLayer* GetImGuiLayer() { return m_ImGuiLayer; }

		static Application& Get() { return *s_Instance; }

		ApplicationCommandLineArgs GetCommandLineArgs() const { return m_Specification.CommandLineArgs; }

		void SubmitToMainThread(const std::function<void()>& func);
		void ExecuteMainThreadQueue();

		uint64_t GetCurrentFrameNumber()const { return m_FrameNumber; }

		float GetDeltaTime() const { return m_DeltaTime; }
		float GetRunningTime() const { return m_RunningTime; }

	private:
		void OnUpdate();

		void Run();
		bool OnWindowClose(WindowCloseEvent& e);
		bool OnWindowResize(WindowResizeEvent& e);
		bool OnAudioEnd(AudioEndEvent& e);
		bool OnRendererSettingsChanged(RendererSettingsChangedEvent& e);
		bool OnWindowRedraw(WindowRedrawEvent& e);

	private:
		ApplicationSpecification m_Specification;
		Scope<Window> m_Window;
		ImGuiLayer* m_ImGuiLayer;
		bool m_Running = true;
		bool m_Minimized = false;
		LayerStack m_LayerStack;
		std::recursive_mutex m_AppThreadQueueMutex;
		std::vector<std::function<void()>>m_AppThreadQueue;
		std::thread::id m_MainThreadID;
		float m_LastFrameTime = 0.0f;
		float m_RunningTime = 0.0f;
		float m_DeltaTime = 0.0f;
		uint64_t m_FrameNumber = 0;
	private:
		static Application* s_Instance;
		friend int ::main(int argc, char** argv);
	};

	// To be defined in CLIENT
	Application* CreateApplication(const ApplicationCommandLineArgs& args);

}

#pragma once

#include "Kaidel/Renderer/GraphicsAPI/Texture.h"

namespace Kaidel {

	enum class DebugVarType : uint8_t
	{
		Int, UInt,
		Float,
		Vec2, Vec3, Vec4,
		Color
	};

	struct DebugVar
	{
		void* Data;
		DebugVarType Type;
	};

	class DebugUtils
	{
	public:

		static void AddDebugTexture(const std::string& name, Ref<Texture> texture)
		{
			m_DebugTextures[name] = texture;
		}

		static std::unordered_map<std::string, Ref<Texture>>& GetDebugTextures()
		{
			return m_DebugTextures;
		}

		static void ResetTextures()
		{
			m_DebugTextures.clear();
		}

		static void AddVar(const std::string& name, DebugVarType type, void* data)
		{
			s_Vars[name] = { data, type };
		}

		static auto& GetVars() { return s_Vars; }

	private:
		static inline std::unordered_map<std::string, Ref<Texture>> m_DebugTextures;

		static inline std::unordered_map<std::string, DebugVar> s_Vars;
	};
}

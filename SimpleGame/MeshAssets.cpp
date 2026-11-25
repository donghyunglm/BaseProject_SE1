#include "stdafx.h"
#include "MeshAssets.h"
#include "JsonData.h"
#include "Renderer.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <wincodec.h>
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <set>
#include <iostream>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

using namespace DirectX;

namespace
{
	struct Vertex
	{
		float position[3] = {};
		float normal[3] = {0.f, 1.f, 0.f};
		float uv[2] = {};
		float joints[4] = {};
		float weights[4] = {1.f, 0.f, 0.f, 0.f};
	};

	struct Transform
	{
		XMFLOAT3 translation = {0.f, 0.f, 0.f};
		XMFLOAT4 rotation = {0.f, 0.f, 0.f, 1.f};
		XMFLOAT3 scale = {1.f, 1.f, 1.f};
	};

	struct Node
	{
		std::string name;
		Transform rest;
		XMFLOAT4X4 matrix;
		bool hasMatrix = false;
		int parent = -1;
		int mesh = -1;
		int skin = -1;
	};

	struct Primitive
	{
		GLuint vao = 0;
		GLuint vertices = 0;
		GLuint indices = 0;
		unsigned int count = 0;
		int material = -1;
	};

	struct Material
	{
		float color[4] = {1.f, 1.f, 1.f, 1.f};
		GLuint texture = 0;
		GLuint normalTexture = 0;
		GLuint roughnessTexture = 0;
		float roughness = 1.f;
		std::string name;
	};

	struct Skin
	{
		std::vector<int> joints;
		std::vector<XMFLOAT4X4> inverseBind;
	};

	struct Channel
	{
		int node = -1;
		std::string path;
		std::string interpolation;
		std::vector<float> times;
		std::vector<XMFLOAT4> values;
	};

	struct Animation
	{
		float duration = 0.f;
		std::vector<Channel> channels;
	};

	struct Model
	{
		std::vector<Node> nodes;
		std::vector<std::vector<Primitive>> meshes;
		std::vector<Material> materials;
		std::vector<GLuint> textures;
		std::vector<Skin> skins;
		std::map<std::string, Animation> animations;
		std::set<std::string> hiddenParts;

		~Model()
		{
			for (auto& mesh : meshes)
			{
				for (auto& primitive : mesh)
				{
					glDeleteBuffers(1, &primitive.vertices);
					glDeleteBuffers(1, &primitive.indices);
					glDeleteVertexArrays(1, &primitive.vao);
				}
			}
			if (!textures.empty())
			{
				glDeleteTextures(static_cast<GLsizei>(textures.size()), textures.data());
			}
		}
	};

	struct GlbReader
	{
		JsonData json;
		std::vector<unsigned char> binary;

		explicit GlbReader(const std::string& path)
		{
			std::ifstream input(path, std::ios::binary | std::ios::ate);
			if (!input || input.tellg() < 20)
			{
				throw std::runtime_error("Cannot open GLB: " + path);
			}
			size_t size = static_cast<size_t>(input.tellg());
			std::vector<unsigned char> bytes(size);
			input.seekg(0);
			input.read(reinterpret_cast<char*>(bytes.data()), size);
			auto word = [&](size_t offset)
			{
				if (offset + 4 > bytes.size())
				{
					throw std::runtime_error("Truncated GLB header");
				}
				uint32_t result;
				memcpy(&result, bytes.data() + offset, 4);
				return result;
			};
			if (word(0) != 0x46546c67 || word(4) != 2 || word(8) != size)
			{
				throw std::runtime_error("Invalid GLB header");
			}
			for (size_t offset = 12; offset < size;)
			{
				size_t length = word(offset);
				uint32_t type = word(offset + 4);
				offset += 8;
				if (length > size - offset)
				{
					throw std::runtime_error("Truncated GLB chunk");
				}
				if (type == 0x4e4f534a)
				{
					json =
					    JsonData::Parse(std::string(bytes.begin() + offset, bytes.begin() + offset + length));
				}
				else if (type == 0x004e4942)
				{
					binary.assign(bytes.begin() + offset, bytes.begin() + offset + length);
				}
				offset += length;
			}
		}

		std::vector<float> Access(int index, int dimensions) const
		{
			if (index < 0)
			{
				return {};
			}
			const JsonData& a = json["accessors"][index];
			const JsonData& view = json["bufferViews"][a["bufferView"].Int(-1)];
			if (a["sparse"].type != JsonData::Null || view["buffer"].Int() != 0)
			{
				throw std::runtime_error("Unsupported sparse or external GLB accessor");
			}
			int type = a["componentType"].Int();
			if (type != 5126 && type != 5125 && type != 5123 && type != 5121)
			{
				throw std::runtime_error("Unsupported GLB component type");
			}
			int width = type == 5126 || type == 5125 ? 4 : (type == 5123 ? 2 : 1);
			size_t count = a["count"].Int();
			size_t stride = view["byteStride"].Int(dimensions * width);
			size_t begin = view["byteOffset"].Int() + a["byteOffset"].Int();
			size_t limit = view["byteOffset"].Int() + view["byteLength"].Int();
			if (stride < static_cast<size_t>(dimensions * width) || limit > binary.size() ||
			    (count && (begin > limit || (count - 1) * stride + dimensions * width > limit - begin)))
			{
				throw std::runtime_error("GLB accessor outside buffer");
			}
			std::vector<float> result(count * dimensions);
			for (size_t item = 0; item < count; ++item)
			{
				for (int component = 0; component < dimensions; ++component)
				{
					const unsigned char* p = binary.data() + begin + item * stride + component * width;
					float value = 0.f;
					if (type == 5126)
					{
						memcpy(&value, p, 4);
					}
					else
					{
						uint32_t integer = 0;
						memcpy(&integer, p, width);
						value = static_cast<float>(integer);
						if (a["normalized"].Bool())
						{
							value /= type == 5123 ? 65535.f : 255.f;
						}
					}
					result[item * dimensions + component] = value;
				}
			}
			return result;
		}
	};

	GLuint DecodeTexture(const unsigned char* bytes, size_t count)
	{
		IWICImagingFactory* factory = NULL;
		IWICStream* stream = NULL;
		IWICBitmapDecoder* decoder = NULL;
		IWICBitmapFrameDecode* frame = NULL;
		IWICFormatConverter* converter = NULL;
		GLuint texture = 0;
		HRESULT result =
		    CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
		if (SUCCEEDED(result))
		{
			result = factory->CreateStream(&stream);
		}
		if (SUCCEEDED(result))
		{
			result = stream->InitializeFromMemory(const_cast<BYTE*>(bytes), static_cast<DWORD>(count));
		}
		if (SUCCEEDED(result))
		{
			result = factory->CreateDecoderFromStream(stream, NULL, WICDecodeMetadataCacheOnLoad, &decoder);
		}
		if (SUCCEEDED(result))
		{
			result = decoder->GetFrame(0, &frame);
		}
		if (SUCCEEDED(result))
		{
			result = factory->CreateFormatConverter(&converter);
		}
		if (SUCCEEDED(result))
		{
			result = converter->Initialize(frame,
			                               GUID_WICPixelFormat32bppRGBA,
			                               WICBitmapDitherTypeNone,
			                               NULL,
			                               0,
			                               WICBitmapPaletteTypeCustom);
		}
		UINT width = 0;
		UINT height = 0;
		if (SUCCEEDED(result))
		{
			result = converter->GetSize(&width, &height);
		}
		if (SUCCEEDED(result) && width > 0 && height > 0 && width <= 8192 && height <= 8192)
		{
			std::vector<BYTE> pixels(static_cast<size_t>(width) * height * 4);
			result = converter->CopyPixels(NULL, width * 4, static_cast<UINT>(pixels.size()), pixels.data());
			if (SUCCEEDED(result))
			{
				glGenTextures(1, &texture);
				glBindTexture(GL_TEXTURE_2D, texture);
				glTexImage2D(
				    GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
				glGenerateMipmap(GL_TEXTURE_2D);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
			}
		}
		if (converter)
		{
			converter->Release();
		}
		if (frame)
		{
			frame->Release();
		}
		if (decoder)
		{
			decoder->Release();
		}
		if (stream)
		{
			stream->Release();
		}
		if (factory)
		{
			factory->Release();
		}
		if (!texture)
		{
			throw std::runtime_error("Cannot decode GLB texture");
		}
		return texture;
	}

	void ReadVector(const JsonData& value, float* destination, int count)
	{
		if (value.array.empty())
		{
			return;
		}
		if (value.array.size() != static_cast<size_t>(count))
		{
			throw std::runtime_error("Invalid GLB vector");
		}
		for (int i = 0; i < count; ++i)
		{
			destination[i] = value[i].Float();
		}
	}

	std::shared_ptr<Model> LoadModel(const std::string& path)
	{
		GlbReader reader(path);
		const JsonData& j = reader.json;
		std::shared_ptr<Model> model(new Model);
		for (const auto& image : j["images"].array)
		{
			const auto& view = j["bufferViews"][image["bufferView"].Int(-1)];
			size_t offset = view["byteOffset"].Int();
			size_t length = view["byteLength"].Int();
			if (offset > reader.binary.size() || length > reader.binary.size() - offset)
			{
				throw std::runtime_error("GLB image outside buffer");
			}
			model->textures.push_back(DecodeTexture(reader.binary.data() + offset, length));
		}
		for (const auto& item : j["materials"].array)
		{
			Material material;
			material.name = item["name"].Text();
			const auto& pbr = item["pbrMetallicRoughness"];
			ReadVector(pbr["baseColorFactor"], material.color, 4);
			material.roughness = pbr["roughnessFactor"].Float(1.f);
			auto textureAt = [&](const JsonData& entry)
			{
				int index = entry["index"].Int(-1);
				return index < 0 ? GLuint(0) : model->textures.at(j["textures"][index]["source"].Int(-1));
			};
			material.normalTexture = textureAt(item["normalTexture"]);
			material.roughnessTexture = textureAt(pbr["metallicRoughnessTexture"]);
			int texture = pbr["baseColorTexture"]["index"].Int(-1);
			if (texture >= 0)
			{
				int source = j["textures"][texture]["source"].Int(-1);
				material.texture = model->textures.at(source);
			}
			model->materials.push_back(material);
		}
		for (const auto& item : j["nodes"].array)
		{
			Node node;
			node.name = item["name"].Text();
			node.mesh = item["mesh"].Int(-1);
			node.skin = item["skin"].Int(-1);
			ReadVector(item["translation"], &node.rest.translation.x, 3);
			ReadVector(item["rotation"], &node.rest.rotation.x, 4);
			ReadVector(item["scale"], &node.rest.scale.x, 3);
			node.hasMatrix = !item["matrix"].array.empty();
			ReadVector(item["matrix"], &node.matrix._11, 16);
			model->nodes.push_back(node);
		}
		for (size_t i = 0; i < model->nodes.size(); ++i)
		{
			for (const auto& child : j["nodes"][i]["children"].array)
			{
				model->nodes.at(child.Int()).parent = static_cast<int>(i);
			}
		}
		for (const auto& item : j["skins"].array)
		{
			Skin skin;
			auto matrices = reader.Access(item["inverseBindMatrices"].Int(-1), 16);
			if (item["joints"].array.size() > 64)
			{
				throw std::runtime_error("Skin exceeds 64 joints");
			}
			for (const auto& joint : item["joints"].array)
			{
				if (joint.Int(-1) < 0 || joint.Int() >= static_cast<int>(model->nodes.size()))
				{
					throw std::runtime_error("Invalid GLB skin joint");
				}
				skin.joints.push_back(joint.Int());
				XMFLOAT4X4 inverse;
				XMStoreFloat4x4(&inverse, XMMatrixIdentity());
				if (!matrices.empty())
				{
					size_t start = skin.inverseBind.size() * 16;
					if (start + 16 > matrices.size())
					{
						throw std::runtime_error("Missing inverse bind");
					}
					memcpy(&inverse, matrices.data() + start, sizeof(inverse));
				}
				skin.inverseBind.push_back(inverse);
			}
			model->skins.push_back(skin);
		}
		for (const auto& item : j["animations"].array)
		{
			Animation animation;
			for (const auto& entry : item["channels"].array)
			{
				Channel channel;
				channel.node = entry["target"]["node"].Int(-1);
				if (channel.node < 0 || channel.node >= static_cast<int>(model->nodes.size()))
				{
					throw std::runtime_error("Invalid GLB animation target");
				}
				channel.path = entry["target"]["path"].Text();
				const auto& sampler = item["samplers"][entry["sampler"].Int()];
				channel.interpolation = sampler["interpolation"].Text("LINEAR");
				if (channel.interpolation != "LINEAR" && channel.interpolation != "STEP")
				{
					throw std::runtime_error("Unsupported GLB animation interpolation");
				}
				int dimensions = channel.path == "rotation" ? 4 : 3;
				channel.times = reader.Access(sampler["input"].Int(-1), 1);
				auto values = reader.Access(sampler["output"].Int(-1), dimensions);
				if (channel.times.empty() || values.size() != channel.times.size() * dimensions)
				{
					throw std::runtime_error("Invalid GLB animation samples");
				}
				for (size_t i = 0; i < channel.times.size(); ++i)
				{
					XMFLOAT4 value(0.f, 0.f, 0.f, 1.f);
					memcpy(&value, values.data() + i * dimensions, dimensions * sizeof(float));
					channel.values.push_back(value);
				}
				animation.duration = std::max(animation.duration, channel.times.back());
				animation.channels.push_back(channel);
			}
			model->animations[item["name"].Text()] = animation;
		}
		for (const auto& mesh : j["meshes"].array)
		{
			model->meshes.emplace_back();
			for (const auto& item : mesh["primitives"].array)
			{
				if (item["mode"].Int(4) != 4)
				{
					throw std::runtime_error("Non-triangle GLB mesh");
				}
				const auto& attributes = item["attributes"];
				auto positions = reader.Access(attributes["POSITION"].Int(-1), 3);
				std::vector<Vertex> vertices(positions.size() / 3);
				for (size_t i = 0; i < vertices.size(); ++i)
				{
					memcpy(vertices[i].position, positions.data() + i * 3, sizeof(float) * 3);
				}

				struct Attribute
				{
					const char* name;
					int count;
					size_t offset;
				};

				Attribute layout[] = {{"NORMAL", 3, offsetof(Vertex, normal)},
				                      {"TEXCOORD_0", 2, offsetof(Vertex, uv)},
				                      {"JOINTS_0", 4, offsetof(Vertex, joints)},
				                      {"WEIGHTS_0", 4, offsetof(Vertex, weights)}};
				for (const auto& attribute : layout)
				{
					auto values = reader.Access(attributes[attribute.name].Int(-1), attribute.count);
					if (values.empty())
					{
						continue;
					}
					if (values.size() != vertices.size() * attribute.count)
					{
						throw std::runtime_error("GLB vertex attribute size mismatch");
					}
					for (size_t i = 0; i < vertices.size(); ++i)
					{
						memcpy(reinterpret_cast<char*>(&vertices[i]) + attribute.offset,
						       values.data() + i * attribute.count,
						       attribute.count * sizeof(float));
					}
				}
				auto sourceIndices = reader.Access(item["indices"].Int(-1), 1);
				std::vector<unsigned int> indices;
				for (float index : sourceIndices)
				{
					if (index < 0 || index >= vertices.size())
					{
						throw std::runtime_error("Invalid GLB index");
					}
					indices.push_back(static_cast<unsigned int>(index));
				}
				if (indices.empty())
				{
					for (unsigned int i = 0; i < vertices.size(); ++i)
					{
						indices.push_back(i);
					}
				}
				model->meshes.back().emplace_back();
				Primitive& primitive = model->meshes.back().back();
				primitive.material = item["material"].Int(-1);
				primitive.count = static_cast<unsigned int>(indices.size());
				glGenVertexArrays(1, &primitive.vao);
				glBindVertexArray(primitive.vao);
				glGenBuffers(1, &primitive.vertices);
				glBindBuffer(GL_ARRAY_BUFFER, primitive.vertices);
				glBufferData(
				    GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
				glGenBuffers(1, &primitive.indices);
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, primitive.indices);
				glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * 4, indices.data(), GL_STATIC_DRAW);
				const int counts[] = {3, 3, 2, 4, 4};
				const size_t offsets[] = {offsetof(Vertex, position),
				                          offsetof(Vertex, normal),
				                          offsetof(Vertex, uv),
				                          offsetof(Vertex, joints),
				                          offsetof(Vertex, weights)};
				for (int i = 0; i < 5; ++i)
				{
					glEnableVertexAttribArray(i);
					glVertexAttribPointer(i,
					                      counts[i],
					                      GL_FLOAT,
					                      GL_FALSE,
					                      sizeof(Vertex),
					                      reinterpret_cast<void*>(offsets[i]));
				}
				glBindVertexArray(0);
			}
		}
		return model;
	}

	std::vector<Transform> Sample(const Model& model, const std::string& name, float time)
	{
		std::vector<Transform> pose;
		for (const auto& node : model.nodes)
		{
			pose.push_back(node.rest);
		}
		auto found = model.animations.find(name);
		if (found == model.animations.end())
		{
			return pose;
		}
		const Animation& animation = found->second;
		bool loop = name == "idle" || name == "walk" || name == "run" || name == "jump_air";
		time = loop && animation.duration > 0 ? fmodf(time, animation.duration)
		                                      : std::min(time, animation.duration);
		for (const Channel& channel : animation.channels)
		{
			auto upper = std::upper_bound(channel.times.begin(), channel.times.end(), time);
			size_t b = std::min(static_cast<size_t>(upper - channel.times.begin()), channel.times.size() - 1);
			size_t a = b ? b - 1 : 0;
			float span = channel.times[b] - channel.times[a];
			float blend = span > 0 ? std::max(0.f, std::min(1.f, (time - channel.times[a]) / span)) : 0.f;
			if (channel.interpolation == "STEP")
			{
				blend = 0;
			}
			XMVECTOR first = XMLoadFloat4(&channel.values[a]);
			XMVECTOR second = XMLoadFloat4(&channel.values[b]);
			Transform& target = pose.at(channel.node);
			if (channel.path == "rotation")
			{
				XMStoreFloat4(&target.rotation, XMQuaternionSlerp(first, second, blend));
			}
			else if (channel.path == "translation")
			{
				XMStoreFloat3(&target.translation, XMVectorLerp(first, second, blend));
			}
			else if (channel.path == "scale")
			{
				XMStoreFloat3(&target.scale, XMVectorLerp(first, second, blend));
			}
		}
		return pose;
	}
} // namespace

struct MeshAssets::Implementation
{
	struct Playback
	{
		std::string clip;
		std::string previous;
		float start = 0.f;
		float transition = 0.f;
		float trigger = -1.f;
		float previousTime = 0.f;
		float yaw = 0.f;
		float lastTime = 0.f;
		float turnStart = -100.f;
		std::string turnClip;
	};

	std::string root;
	GLuint program = 0;
	bool comInitialized = false;
	float blendSeconds = 0.2f;
	std::map<std::string, std::shared_ptr<Model>> models;
	std::map<std::string, GLint> uniforms;
	std::map<unsigned int, Playback> playback;
};

MeshAssets::MeshAssets()
    : m_Impl(new Implementation)
{
}

MeshAssets::~MeshAssets()
{
	Shutdown();
}

bool MeshAssets::Initialize(const std::string& root)
{
	Shutdown();
	m_Impl->root = root;
	m_Impl->comInitialized = SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED));
	try
	{
		GLuint program = glCreateProgram();
		m_Impl->program = program;
		for (auto entry : {std::make_pair("./Shaders/SkinnedMesh.vs", GL_VERTEX_SHADER),
		                   std::make_pair("./Shaders/SkinnedMesh.fs", GL_FRAGMENT_SHADER)})
		{
			std::ifstream input(entry.first);
			std::ostringstream text;
			text << input.rdbuf();
			std::string source = text.str();
			const char* raw = source.c_str();
			GLuint shader = glCreateShader(entry.second);
			glShaderSource(shader, 1, &raw, NULL);
			glCompileShader(shader);
			GLint ready = 0;
			glGetShaderiv(shader, GL_COMPILE_STATUS, &ready);
			if (!ready)
			{
				char log[2048] = {};
				glGetShaderInfoLog(shader, sizeof(log), NULL, log);
				glDeleteShader(shader);
				throw std::runtime_error(log);
			}
			glAttachShader(program, shader);
			glDeleteShader(shader);
		}
		glLinkProgram(program);
		GLint ready = 0;
		glGetProgramiv(program, GL_LINK_STATUS, &ready);
		if (!ready)
		{
			throw std::runtime_error("Mesh shader linking failed");
		}
		auto graph = JsonData::Load(root + "/Definitions/animation_graph.json");
		m_Impl->blendSeconds = graph["locomotion"]["speed_blend"]["fade_seconds"].Float(0.2f);
		auto manifest = JsonData::Load(root + "/asset_manifest.json");
		auto humanParts = JsonData::Load(root + "/Definitions/human_parts.json");
		for (const auto& item : manifest["assets"].array)
		{
			std::string name = item["file"].Text();
			if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
			{
				throw std::runtime_error("Invalid asset filename");
			}
			std::string key = name.substr(0, name.find_last_of('.'));
			auto model = LoadModel(root + "/Exports/" + name);
			if (key.find("human_") == 0)
			{
				const auto& profile = humanParts["profiles"][key.substr(6)];
				for (const auto& part : profile["parts"].array)
				{
					for (const auto& slot : humanParts["swap_rules"]["clothing_torso"]["hide_slots"].array)
					{
						if (part["slot"].Text() == slot.Text())
						{
							model->hiddenParts.insert(part["object"].Text());
						}
					}
				}
			}
			m_Impl->models[key] = model;
		}
		std::cout << "[assets] glb_models_loaded=" << m_Impl->models.size() << std::endl;
		return true;
	}
	catch (const std::exception& error)
	{
		std::cerr << "[assets] initialization_failed: " << error.what() << std::endl;
		Shutdown();
		return false;
	}
}

void MeshAssets::Shutdown()
{
	m_Impl->models.clear();
	m_Impl->uniforms.clear();
	m_Impl->playback.clear();
	if (m_Impl->program)
	{
		glDeleteProgram(m_Impl->program);
	}
	m_Impl->program = 0;
	if (m_Impl->comInitialized)
	{
		CoUninitialize();
	}
	m_Impl->comInitialized = false;
}

size_t MeshAssets::LoadedModelCount() const
{
	return m_Impl->models.size();
}

void MeshAssets::Draw(Renderer& renderer,
                      const Actor& actor,
                      float cameraX,
                      float cameraZ,
                      int width,
                      int height,
                      float time,
                      const std::string& clip,
                      float yaw,
                      float playbackRate,
                      float flash,
                      float triggerTime)
{
	auto found = m_Impl->models.find(actor.GetModelName());
	if (found == m_Impl->models.end())
	{
		return;
	}
	const Model& model = *found->second;
	auto& state = m_Impl->playback[actor.GetId()];
	float dt = std::max(0.f, time - state.lastTime);
	if (state.clip != clip || state.trigger != triggerTime)
	{
		state.previous = state.clip;
		state.previousTime = (time - state.start) * playbackRate;
		float phase = 0.f;
		if ((clip == "walk" || clip == "run") && (state.clip == "walk" || state.clip == "run"))
		{
			float previousDuration = model.animations.at(state.clip).duration;
			phase = fmodf(state.previousTime, previousDuration) / previousDuration;
		}
		state.clip = clip;
		state.trigger = triggerTime;
		state.start = time;
		state.transition = time;
		auto animation = model.animations.find(clip);
		if (animation != model.animations.end())
		{
			state.start -= phase * animation->second.duration / playbackRate;
		}
	}
	float deltaYaw = atan2f(sinf(yaw - state.yaw), cosf(yaw - state.yaw));
	if (fabsf(deltaYaw) > 0.785398f && time - state.turnStart > 0.75f && model.animations.count("turn_base"))
	{
		state.turnClip = deltaYaw > 0.f ? "turn_left" : "turn_right";
		state.turnStart = time;
	}
	state.yaw += deltaYaw * (1.f - expf(-dt / 0.16f));
	state.lastTime = time;
	auto pose = Sample(model, clip, std::max(0.f, (time - state.start) * playbackRate));
	float fade = std::min(1.f, dt > 0.5f ? 1.f : (time - state.transition) / m_Impl->blendSeconds);
	if (fade < 1.f && !state.previous.empty())
	{
		auto previous = Sample(model, state.previous, state.previousTime);
		for (size_t i = 0; i < pose.size(); ++i)
		{
			XMStoreFloat3(&pose[i].translation,
			              XMVectorLerp(XMLoadFloat3(&previous[i].translation),
			                           XMLoadFloat3(&pose[i].translation),
			                           fade));
			XMStoreFloat4(&pose[i].rotation,
			              XMQuaternionSlerp(
			                  XMLoadFloat4(&previous[i].rotation), XMLoadFloat4(&pose[i].rotation), fade));
			XMStoreFloat3(&pose[i].scale,
			              XMVectorLerp(XMLoadFloat3(&previous[i].scale), XMLoadFloat3(&pose[i].scale), fade));
		}
	}
	std::vector<XMFLOAT4X4> world(model.nodes.size());
	if (!state.turnClip.empty() && time - state.turnStart < 0.75f)
	{
		// Layer the authored turn posture over locomotion. Heading owns root yaw, so it is not doubled.
		auto reference = Sample(model, "turn_base", 0.f);
		auto turn = Sample(model, state.turnClip, time - state.turnStart);
		for (size_t i = 0; i < pose.size(); ++i)
		{
			if (model.nodes[i].name == "root")
			{
				continue;
			}
			XMVECTOR delta = XMQuaternionMultiply(XMQuaternionInverse(XMLoadFloat4(&reference[i].rotation)),
			                                      XMLoadFloat4(&turn[i].rotation));
			XMStoreFloat4(&pose[i].rotation, XMQuaternionMultiply(XMLoadFloat4(&pose[i].rotation), delta));
		}
	}
	std::vector<bool> ready(model.nodes.size(), false);
	std::function<void(size_t)> calculate = [&](size_t i)
	{
		if (ready[i])
		{
			return;
		}
		const Node& node = model.nodes[i];
		const Transform& transform = pose[i];
		XMMATRIX local = node.hasMatrix
		                     ? XMLoadFloat4x4(&node.matrix)
		                     : XMMatrixScaling(transform.scale.x, transform.scale.y, transform.scale.z) *
		                           XMMatrixRotationQuaternion(XMLoadFloat4(&transform.rotation)) *
		                           XMMatrixTranslation(transform.translation.x,
		                                               transform.translation.y,
		                                               transform.translation.z);
		if (node.parent >= 0)
		{
			calculate(node.parent);
			local *= XMLoadFloat4x4(&world[node.parent]);
		}
		XMStoreFloat4x4(&world[i], local);
		ready[i] = true;
	};
	for (size_t i = 0; i < model.nodes.size(); ++i)
	{
		calculate(i);
	}
	GLuint program = m_Impl->program;
	glUseProgram(program);
	auto uniform = [&](const char* name)
	{
		auto cached = m_Impl->uniforms.find(name);
		if (cached != m_Impl->uniforms.end())
		{
			return cached->second;
		}
		GLint location = glGetUniformLocation(program, name);
		m_Impl->uniforms[name] = location;
		return location;
	};
	const ActorTransform& transform = actor.GetWorldTransform();
	const ActorColor& tint = actor.GetColor();
	glUniform4f(uniform("u_Instance"), transform.x, 0.f, transform.z, transform.scale);
	glUniform1f(uniform("u_Height"), transform.y);
	glUniform1f(uniform("u_Yaw"), state.yaw);
	glUniform1f(uniform("u_Flash"), flash);
	glUniform2f(uniform("u_Camera"), cameraX, cameraZ);
	glUniform2f(uniform("u_Viewport"), static_cast<float>(width), static_cast<float>(height));
	glUniform1i(uniform("u_Texture"), 0);
	glUniform1i(uniform("u_NormalTexture"), 1);
	glUniform1i(uniform("u_RoughnessTexture"), 2);
	glActiveTexture(GL_TEXTURE0);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDisable(GL_CULL_FACE);
	int uploadedSkin = -2;
	for (size_t i = 0; i < model.nodes.size(); ++i)
	{
		const Node& node = model.nodes[i];
		if (node.mesh < 0 || model.hiddenParts.count(node.name))
		{
			continue;
		}
		glUniformMatrix4fv(uniform("u_Node"), 1, GL_FALSE, &world[i]._11);
		glUniform1i(uniform("u_Skinned"), node.skin >= 0);
		if (node.skin >= 0 && node.skin != uploadedSkin)
		{
			const Skin& skin = model.skins.at(node.skin);
			std::array<XMFLOAT4X4, 64> matrices;
			for (size_t k = 0; k < skin.joints.size(); ++k)
			{
				XMStoreFloat4x4(&matrices[k],
				                XMLoadFloat4x4(&skin.inverseBind[k]) *
				                    XMLoadFloat4x4(&world.at(skin.joints[k])));
			}
			glUniformMatrix4fv(
			    uniform("u_Bones"), static_cast<GLsizei>(skin.joints.size()), GL_FALSE, &matrices[0]._11);
		}
		uploadedSkin = node.skin;
		for (const Primitive& primitive : model.meshes.at(node.mesh))
		{
			Material fallback;
			const Material& material =
			    primitive.material < 0 ? fallback : model.materials.at(primitive.material);
			glUniform4fv(uniform("u_Color"), 1, material.color);
			bool colorClothing = material.name == "cloth" || material.name == "armor";
			const ActorColor* overrideColor = actor.FindMaterialColor(material.name);
			glUniform1i(uniform("u_OverrideColor"), overrideColor != NULL);
			glUniform4f(uniform("u_Tint"),
			            colorClothing ? tint.red : 1.f,
			            colorClothing ? tint.green : 1.f,
			            colorClothing ? tint.blue : 1.f,
			            tint.alpha);
			if (overrideColor)
			{
				glUniform4f(uniform("u_Tint"),
				            overrideColor->red,
				            overrideColor->green,
				            overrideColor->blue,
				            overrideColor->alpha);
			}
			glUniform1i(uniform("u_Textured"), material.texture != 0);
			glUniform1i(uniform("u_HasNormal"), material.normalTexture != 0);
			glUniform1i(uniform("u_HasRoughness"), material.roughnessTexture != 0);
			glUniform1f(uniform("u_Roughness"), material.roughness);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, material.normalTexture);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, material.roughnessTexture);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, material.texture);
			glBindVertexArray(primitive.vao);
			renderer.DrawIndexedTriangles(primitive.count);
		}
	}
	glBindVertexArray(0);
	glDisable(GL_DEPTH_TEST);
}

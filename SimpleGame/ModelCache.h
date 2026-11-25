#pragma once

#include <map>
#include <string>
#include <vector>

enum PrimitiveShape
{
	PRIMITIVE_RECTANGLE,
	PRIMITIVE_ELLIPSE
};

struct ModelPart
{
	PrimitiveShape shape;
	float offsetX;
	float offsetY;
	float sizeX;
	float sizeY;
	float red;
	float green;
	float blue;
	float alpha;
	int animationChannel;
};

struct ModelDefinition
{
	std::string name;
	std::vector<ModelPart> parts;
};

class ModelCache
{
  public:
	bool Initialize(const char* cachePath);
	const ModelDefinition* Find(const std::string& name) const;
	bool WasLoadedFromFile() const;

  private:
	bool Load(const char* cachePath);
	bool Save(const char* cachePath) const;
	void GenerateDefaultModels();

	std::map<std::string, ModelDefinition> m_Models;
	bool m_LoadedFromFile = false;
};

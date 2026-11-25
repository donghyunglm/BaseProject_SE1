#include "stdafx.h"
#include "ModelCache.h"
#include <fstream>
#include <sstream>

bool ModelCache::Initialize(const char* cachePath)
{
	m_Models.clear();
	m_LoadedFromFile = Load(cachePath);

	if (m_LoadedFromFile)
	{
		return true;
	}

	GenerateDefaultModels();
	return Save(cachePath);
}

const ModelDefinition* ModelCache::Find(const std::string& name) const
{
	std::map<std::string, ModelDefinition>::const_iterator found = m_Models.find(name);

	if (found == m_Models.end())
	{
		return NULL;
	}

	return &found->second;
}

bool ModelCache::WasLoadedFromFile() const
{
	return m_LoadedFromFile;
}

bool ModelCache::Load(const char* cachePath)
{
	std::ifstream file(cachePath);

	if (!file)
	{
		return false;
	}

	std::string line;
	ModelDefinition* currentModel = NULL;

	while (getline(file, line))
	{
		if (line.empty() || line[0] == '#')
		{
			continue;
		}

		std::istringstream stream(line);
		std::string command;
		stream >> command;

		if (command == "MODEL")
		{
			std::string name;
			stream >> name;

			if (name.empty())
			{
				return false;
			}

			ModelDefinition model;
			model.name = name;
			m_Models[name] = model;
			currentModel = &m_Models[name];
		}
		else if (command == "PART" && currentModel != NULL)
		{
			std::string shapeName;
			ModelPart part;
			stream >> shapeName >> part.offsetX >> part.offsetY >> part.sizeX >> part.sizeY >> part.red >>
			    part.green >> part.blue >> part.alpha >> part.animationChannel;

			if (!stream)
			{
				return false;
			}

			part.shape = shapeName == "ELLIPSE" ? PRIMITIVE_ELLIPSE : PRIMITIVE_RECTANGLE;
			currentModel->parts.push_back(part);
		}
		else if (command == "END")
		{
			currentModel = NULL;
		}
	}

	return !m_Models.empty();
}

bool ModelCache::Save(const char* cachePath) const
{
	std::ofstream file(cachePath);

	if (!file)
	{
		return false;
	}

	file << "# BaseProject_SE primitive model cache v1\n";

	for (std::map<std::string, ModelDefinition>::const_iterator model = m_Models.begin();
	     model != m_Models.end();
	     ++model)
	{
		file << "MODEL " << model->first << "\n";

		for (size_t index = 0; index < model->second.parts.size(); ++index)
		{
			const ModelPart& part = model->second.parts[index];
			file << "PART " << (part.shape == PRIMITIVE_ELLIPSE ? "ELLIPSE" : "RECTANGLE") << " "
			     << part.offsetX << " " << part.offsetY << " " << part.sizeX << " " << part.sizeY << " "
			     << part.red << " " << part.green << " " << part.blue << " " << part.alpha << " "
			     << part.animationChannel << "\n";
		}

		file << "END\n";
	}

	return true;
}

void ModelCache::GenerateDefaultModels()
{
	const char* defaultCache = "MODEL player\n"
	                           "PART RECTANGLE -5 7 4 12 0.55 0.55 0.58 1 1\n"
	                           "PART RECTANGLE 5 7 4 12 0.48 0.48 0.52 1 2\n"
	                           "PART RECTANGLE -13 22 4 15 0.75 0.75 0.78 1 2\n"
	                           "PART RECTANGLE 13 22 4 15 0.65 0.65 0.70 1 1\n"
	                           "PART RECTANGLE 0 22 13 22 1 1 1 1 3\n"
	                           "PART ELLIPSE 0 40 9 10 1.15 1.15 1.15 1 3\n"
	                           "PART RECTANGLE 0 47 9 3 0.08 0.08 0.09 1 3\n"
	                           "PART ELLIPSE 0 25 6 6 0.25 0.90 1.10 0.35 4\n"
	                           "END\n"
	                           "MODEL villager\n"
	                           "PART RECTANGLE -5 7 4 12 0.55 0.55 0.58 1 1\n"
	                           "PART RECTANGLE 5 7 4 12 0.48 0.48 0.52 1 2\n"
	                           "PART RECTANGLE -12 22 4 14 0.75 0.75 0.78 1 2\n"
	                           "PART RECTANGLE 12 22 4 14 0.65 0.65 0.70 1 1\n"
	                           "PART RECTANGLE 0 22 11 21 1 1 1 1 3\n"
	                           "PART ELLIPSE 0 39 9 10 1.12 1.12 1.12 1 3\n"
	                           "PART RECTANGLE 0 46 9 3 0.10 0.10 0.12 1 3\n"
	                           "END\n"
	                           "MODEL beast\n"
	                           "PART ELLIPSE 0 12 16 8 0.68 0.72 0.74 1 3\n"
	                           "PART ELLIPSE 15 17 7 6 0.82 0.86 0.86 1 3\n"
	                           "PART RECTANGLE -9 3 3 9 0.45 0.48 0.50 1 1\n"
	                           "PART RECTANGLE 9 3 3 9 0.45 0.48 0.50 1 2\n"
	                           "PART ELLIPSE 19 18 2 2 1.15 0.22 0.20 1 4\n"
	                           "END\n"
	                           "MODEL core_item\n"
	                           "PART ELLIPSE 0 10 9 9 0.85 0.18 0.22 0.45 4\n"
	                           "PART ELLIPSE 0 10 4 4 1.10 0.62 0.28 1 4\n"
	                           "END\n"
	                           "MODEL medicine_item\n"
	                           "PART RECTANGLE 0 8 9 7 0.25 0.75 0.62 1 0\n"
	                           "PART RECTANGLE 0 8 2 6 0.88 0.95 0.90 1 0\n"
	                           "PART RECTANGLE 0 8 6 2 0.88 0.95 0.90 1 0\n"
	                           "END\n"
	                           "MODEL energy_projectile\n"
	                           "PART ELLIPSE 0 0 12 7 0.20 0.68 1 0.28 4\n"
	                           "PART ELLIPSE 0 0 6 4 0.58 0.92 1 0.92 4\n"
	                           "PART ELLIPSE 1 0 2 2 1 1 1 1 4\n"
	                           "END\n"
	                           "MODEL village_well\n"
	                           "PART ELLIPSE 0 6 19 8 0.48 0.52 0.56 1 0\n"
	                           "PART RECTANGLE 0 12 28 12 0.56 0.58 0.60 1 0\n"
	                           "PART ELLIPSE 0 18 17 7 0.72 0.76 0.78 1 0\n"
	                           "PART ELLIPSE 0 18 12 4 0.05 0.16 0.20 1 0\n"
	                           "PART RECTANGLE -15 31 3 30 0.42 0.34 0.26 1 0\n"
	                           "PART RECTANGLE 15 31 3 30 0.42 0.34 0.26 1 0\n"
	                           "PART RECTANGLE 0 45 34 3 0.38 0.31 0.24 1 0\n"
	                           "END\n"
	                           "MODEL market_stall\n"
	                           "PART RECTANGLE -15 21 3 40 0.44 0.34 0.25 1 0\n"
	                           "PART RECTANGLE 15 21 3 40 0.44 0.34 0.25 1 0\n"
	                           "PART RECTANGLE 0 12 34 13 0.50 0.40 0.30 1 0\n"
	                           "PART RECTANGLE 0 42 38 7 0.74 0.30 0.24 1 0\n"
	                           "PART RECTANGLE -10 42 6 7 0.88 0.72 0.42 1 0\n"
	                           "PART RECTANGLE 10 42 6 7 0.88 0.72 0.42 1 0\n"
	                           "END\n"
	                           "MODEL lamp_post\n"
	                           "PART RECTANGLE 0 20 4 37 0.32 0.38 0.42 1 0\n"
	                           "PART RECTANGLE 0 4 12 4 0.38 0.43 0.46 1 0\n"
	                           "PART ELLIPSE 0 40 9 8 0.35 0.82 0.92 0.42 4\n"
	                           "PART ELLIPSE 0 40 4 4 0.86 1 1 1 4\n"
	                           "END\n"
	                           "MODEL village_bench\n"
	                           "PART RECTANGLE 0 12 30 5 0.64 0.48 0.34 1 0\n"
	                           "PART RECTANGLE 0 20 30 4 0.58 0.42 0.30 1 0\n"
	                           "PART RECTANGLE -11 5 3 11 0.30 0.32 0.34 1 0\n"
	                           "PART RECTANGLE 11 5 3 11 0.30 0.32 0.34 1 0\n"
	                           "END\n"
	                           "MODEL supply_crate\n"
	                           "PART RECTANGLE 0 11 24 22 0.70 0.58 0.40 1 0\n"
	                           "PART RECTANGLE 0 11 3 22 0.36 0.30 0.24 1 0\n"
	                           "PART RECTANGLE 0 11 24 3 0.36 0.30 0.24 1 0\n"
	                           "END\n"
	                           "MODEL village_sign\n"
	                           "PART RECTANGLE 0 16 4 31 0.42 0.34 0.24 1 0\n"
	                           "PART RECTANGLE 0 32 28 14 0.62 0.50 0.34 1 0\n"
	                           "PART RECTANGLE 0 32 18 2 0.22 0.44 0.48 1 0\n"
	                           "END\n"
	                           "MODEL village_fence\n"
	                           "PART RECTANGLE 0 12 34 5 0.58 0.52 0.43 1 0\n"
	                           "PART RECTANGLE -13 12 4 24 0.46 0.40 0.34 1 0\n"
	                           "PART RECTANGLE 13 12 4 24 0.46 0.40 0.34 1 0\n"
	                           "END\n";

	std::istringstream input(defaultCache);
	std::string line;
	ModelDefinition* currentModel = NULL;

	while (getline(input, line))
	{
		std::istringstream stream(line);
		std::string command;
		stream >> command;

		if (command == "MODEL")
		{
			ModelDefinition model;
			stream >> model.name;
			m_Models[model.name] = model;
			currentModel = &m_Models[model.name];
		}
		else if (command == "PART" && currentModel != NULL)
		{
			std::string shapeName;
			ModelPart part;
			stream >> shapeName >> part.offsetX >> part.offsetY >> part.sizeX >> part.sizeY >> part.red >>
			    part.green >> part.blue >> part.alpha >> part.animationChannel;
			part.shape = shapeName == "ELLIPSE" ? PRIMITIVE_ELLIPSE : PRIMITIVE_RECTANGLE;
			currentModel->parts.push_back(part);
		}
		else if (command == "END")
		{
			currentModel = NULL;
		}
	}
}

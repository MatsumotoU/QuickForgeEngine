#include "ProjectGenerator.h"
#include "ProjectGeneratorSystemCore.h"

#define NOMINMAX
#include <Windows.h>

#include <imgui.h>
#include "core/file/FileUtility.h"
#include "core/string/MyString.h"
#include "framework/window/WindowCoreFrameWork.h"
#include "framework/window/WindowDialogFramework.h"

#include <imgui_stdlib.h>
#include <nlohmann/json.hpp>
#include <shellapi.h>

#include <algorithm>
#include <cfloat>
#include <cctype>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>

using namespace QFE::APPLICATION;

namespace
{
	namespace ed = ax::NodeEditor;

	constexpr const char* kPremakeProjectKinds[] = {
		"StaticLib",
		"SharedLib",
		"ConsoleApp",
		"WindowedApp",
		"None",
		"Utility",
	};

	bool IsLibraryKind(PremakeProjectKind kind)
	{
		return kind == PremakeProjectKind::StaticLib ||
			kind == PremakeProjectKind::SharedLib;
	}

	bool InheritsDependencies(ProjectLinkDependencyMode mode)
	{
		return mode == ProjectLinkDependencyMode::Transitive;
	}

	ImVec4 GetLinkColor(ProjectLinkDependencyMode mode)
	{
		switch (mode) {
		case ProjectLinkDependencyMode::Transitive:
			return ImVec4(0.95f, 0.20f, 0.20f, 1.0f);
		case ProjectLinkDependencyMode::DirectOnly:
			return ImVec4(0.20f, 0.85f, 0.35f, 1.0f);
		default:
			return ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
		}
	}

	ImVec4 GetExternalNodeBackgroundColor()
	{
		return ImVec4(0.30f, 0.10f, 0.40f, 0.95f);
	}

	ImVec4 GetExternalNodeBorderColor()
	{
		return ImVec4(0.78f, 0.35f, 0.95f, 1.0f);
	}

	ImVec4 GetExternalNodeTextColor()
	{
		return ImVec4(0.88f, 0.65f, 1.0f, 1.0f);
	}

	float GetLinkThickness()
	{
		return 2.5f;
	}

	bool IsExecutableKind(PremakeProjectKind kind)
	{
		return kind == PremakeProjectKind::ConsoleApp ||
			kind == PremakeProjectKind::WindowedApp;
	}

	bool HasCompileSourceFile(const std::filesystem::path& directoryPath)
	{
		std::error_code error;
		if (!std::filesystem::is_directory(directoryPath, error)) {
			return false;
		}

		std::filesystem::recursive_directory_iterator iterator(
			directoryPath, std::filesystem::directory_options::skip_permission_denied,
			error);
		const std::filesystem::recursive_directory_iterator end;
		while (iterator != end) {
			if (iterator->is_regular_file(error)) {
				const std::string extension =
					iterator->path().extension().generic_string();
				if (extension == ".c" || extension == ".cc" ||
					extension == ".cpp" || extension == ".cxx") {
					return true;
				}
			}
			error.clear();
			iterator.increment(error);
			if (error) {
				error.clear();
			}
		}
		return false;
	}

	struct FrameworkPlatformSources {
		const char* displayName;
		const char* premakeSystem;
		std::vector<std::filesystem::path> sourceFiles;
	};

	bool IsCompileSourceFile(const std::filesystem::path& path)
	{
		std::string extension = path.extension().generic_string();
		std::transform(extension.begin(), extension.end(), extension.begin(),
			[](unsigned char character) {
				return static_cast<char>(std::tolower(character));
			});
		return extension == ".c" || extension == ".cc" ||
			extension == ".cpp" || extension == ".cxx" ||
			extension == ".m" || extension == ".mm";
	}

	std::vector<FrameworkPlatformSources> FindFrameworkPlatformSources(
		const std::filesystem::path& directoryPath)
	{
		std::vector<FrameworkPlatformSources> platforms = {
			{ "Windows", "windows", {} },
			{ "Linux", "linux", {} },
			{ "macOS", "macosx", {} },
		};

		std::error_code error;
		if (!std::filesystem::is_directory(directoryPath, error)) {
			return platforms;
		}

		std::filesystem::recursive_directory_iterator iterator(
			directoryPath, std::filesystem::directory_options::skip_permission_denied,
			error);
		const std::filesystem::recursive_directory_iterator end;
		while (iterator != end) {
			if (iterator->is_regular_file(error) &&
				IsCompileSourceFile(iterator->path())) {
				std::error_code relativeError;
				const std::filesystem::path relativePath = std::filesystem::relative(
					iterator->path(), directoryPath, relativeError);
				if (!relativeError) {
					std::string searchablePath = relativePath.generic_string();
					std::transform(searchablePath.begin(), searchablePath.end(),
						searchablePath.begin(), [](unsigned char character) {
							return static_cast<char>(std::tolower(character));
						});
					if (searchablePath.find("windows") != std::string::npos ||
						searchablePath.find("win32") != std::string::npos) {
						platforms[0].sourceFiles.push_back(relativePath);
					}
					if (searchablePath.find("linux") != std::string::npos) {
						platforms[1].sourceFiles.push_back(relativePath);
					}
					if (searchablePath.find("macos") != std::string::npos ||
						searchablePath.find("macosx") != std::string::npos) {
						platforms[2].sourceFiles.push_back(relativePath);
					}
				}
			}
			error.clear();
			iterator.increment(error);
			if (error) {
				error.clear();
			}
		}

		for (FrameworkPlatformSources& platform : platforms) {
			std::sort(platform.sourceFiles.begin(), platform.sourceFiles.end());
			platform.sourceFiles.erase(std::unique(platform.sourceFiles.begin(),
				platform.sourceFiles.end()), platform.sourceFiles.end());
		}
		return platforms;
	}

	void RefreshFrameworkOperatingSystems(ProjectNode& node)
	{
		node.supportedOperatingSystems.clear();
		if (!node.isFrameworkLayer) {
			return;
		}
		for (const FrameworkPlatformSources& platform :
			FindFrameworkPlatformSources(node.directoryPath)) {
			if (!platform.sourceFiles.empty()) {
				node.supportedOperatingSystems.emplace_back(platform.displayName);
			}
		}
	}

	std::string GetSupportedOperatingSystemsLabel(const ProjectNode& node)
	{
		if (node.supportedOperatingSystems.empty()) {
			return "Supported OS: (not detected)";
		}
		std::string label = "Supported OS: ";
		for (std::size_t index = 0;
			index < node.supportedOperatingSystems.size(); ++index) {
			if (index != 0) {
				label += ", ";
			}
			label += node.supportedOperatingSystems[index];
		}
		return label;
	}

	PremakeProjectKind GetGeneratedProjectKind(const ProjectNode& node,
		const ProjectConfigurationSettings& settings)
	{
		if (settings.kind == PremakeProjectKind::None) {
			return PremakeProjectKind::Utility;
		}
		if (IsLibraryKind(settings.kind) &&
			!HasCompileSourceFile(node.directoryPath)) {
			return PremakeProjectKind::Utility;
		}
		return settings.kind;
	}

	// Node Editor treats node, pin, and link IDs as the same ImGui hit-test ID.
	// Reserve distinct high bits for each type. A simple nodeId * 2 + 1
	// can collide with another node's input pin and turn dragging into linking.
	constexpr std::uintptr_t kNodeEditorIdPayloadMask =
		(std::uintptr_t(1) << 60) - 1;
	constexpr std::uintptr_t kNodeEditorNodeIdTag =
		std::uintptr_t(1) << 60;
	constexpr std::uintptr_t kNodeEditorInputPinIdTag =
		std::uintptr_t(2) << 60;
	constexpr std::uintptr_t kNodeEditorOutputPinIdTag =
		std::uintptr_t(3) << 60;
	constexpr std::uintptr_t kNodeEditorLinkIdTag =
		std::uintptr_t(4) << 60;
	constexpr std::uintptr_t kNodeEditorGroupIdTag =
		std::uintptr_t(5) << 60;

	std::uintptr_t EncodeNodeEditorId(
		std::uintptr_t tag, std::uint64_t id)
	{
		return tag | (static_cast<std::uintptr_t>(id) &
			kNodeEditorIdPayloadMask);
	}

	std::uint64_t DecodeNodeEditorNodeId(ed::NodeId id)
	{
		const std::uintptr_t encoded = static_cast<std::uintptr_t>(id);
		if ((encoded & ~kNodeEditorIdPayloadMask) != kNodeEditorNodeIdTag) {
			return 0;
		}
		return static_cast<std::uint64_t>(encoded & kNodeEditorIdPayloadMask);
	}

	std::uint64_t DecodeNodeEditorGroupId(ed::NodeId id)
	{
		const std::uintptr_t encoded = static_cast<std::uintptr_t>(id);
		if ((encoded & ~kNodeEditorIdPayloadMask) != kNodeEditorGroupIdTag) {
			return 0;
		}
		return static_cast<std::uint64_t>(encoded & kNodeEditorIdPayloadMask);
	}

	std::uint64_t DecodeNodeEditorLinkId(ed::LinkId id)
	{
		const std::uintptr_t encoded = static_cast<std::uintptr_t>(id);
		if ((encoded & ~kNodeEditorIdPayloadMask) != kNodeEditorLinkIdTag) {
			return 0;
		}
		return static_cast<std::uint64_t>(encoded & kNodeEditorIdPayloadMask);
	}

	ed::NodeId ToEditorNodeId(std::uint64_t id)
	{
		return ed::NodeId(EncodeNodeEditorId(kNodeEditorNodeIdTag, id));
	}

	ed::PinId ToInputPinId(std::uint64_t id)
	{
		return ed::PinId(EncodeNodeEditorId(kNodeEditorInputPinIdTag, id));
	}

	ed::PinId ToOutputPinId(std::uint64_t id)
	{
		return ed::PinId(EncodeNodeEditorId(kNodeEditorOutputPinIdTag, id));
	}

	ed::LinkId ToEditorLinkId(std::uint64_t id)
	{
		return ed::LinkId(EncodeNodeEditorId(kNodeEditorLinkIdTag, id));
	}

	ed::NodeId ToEditorGroupId(std::uint64_t id)
	{
		return ed::NodeId(EncodeNodeEditorId(kNodeEditorGroupIdTag, id));
	}

	bool GetGroupContentBounds(
		const QFE::FRAMEWORK::NodeEditorFramework& editor,
		const ProjectGroup& group,
		ImVec2& minimum, ImVec2& maximum)
	{
		const ed::NodeId groupId = ToEditorGroupId(group.id);
		const ImVec2 position = editor.GetNodePosition(groupId);
		const ImVec2 size = editor.GetNodeSize(groupId);
		if (position.x == FLT_MAX || position.y == FLT_MAX ||
			size.x <= 0.0f || size.y <= 0.0f) {
			return false;
		}
		const ImVec4 padding = editor.GetNodePadding();
		minimum = ImVec2(position.x + padding.x, position.y + padding.y);
		maximum = ImVec2(position.x + size.x - padding.z,
			position.y + size.y - padding.w);
		return minimum.x < maximum.x && minimum.y < maximum.y;
	}

	struct ParsedPremakeProject {
		struct FilteredValue {
			std::string filter;
			std::string value;
		};
		std::string name;
		std::filesystem::path directoryPath;
		PremakeProjectKind kind = PremakeProjectKind::StaticLib;
		bool isFrameworkLayer = false;
		std::string groupName;
		std::vector<std::string> includePaths;
		std::vector<std::string> preBuildCommands;
		std::vector<std::string> postBuildCommands;
		std::vector<FilteredValue> kinds;
		std::vector<FilteredValue> filteredIncludePaths;
		std::vector<FilteredValue> defines;
		std::vector<FilteredValue> filteredPreBuildCommands;
		std::vector<FilteredValue> filteredPostBuildCommands;
		std::vector<FilteredValue> links;
		std::vector<FilteredValue> libraryDirectories;
	};

	std::string Trim(std::string_view value)
	{
		std::size_t begin = 0;
		while (begin < value.size() &&
			std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
			++begin;
		}

		std::size_t end = value.size();
		while (end > begin &&
			std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
			--end;
		}
		return std::string(value.substr(begin, end - begin));
	}

	bool TryExtractQuotedString(std::string_view value,
		std::size_t searchBegin, std::string& result)
	{
		for (std::size_t index = searchBegin; index < value.size(); ++index) {
			const char quote = value[index];
			if (quote != '"' && quote != '\'') {
				continue;
			}

			std::string parsed;
			for (++index; index < value.size(); ++index) {
				const char character = value[index];
				if (character == '\\' && index + 1 < value.size()) {
					const char escaped = value[++index];
					if (escaped == 'n') {
						parsed.push_back('\n');
					} else {
						parsed.push_back(escaped);
					}
					continue;
				}
				if (character == quote) {
					result = std::move(parsed);
					return true;
				}
				parsed.push_back(character);
			}
			return false;
		}
		return false;
	}

	std::vector<std::string> ExtractQuotedStrings(std::string_view value)
	{
		std::vector<std::string> strings;
		std::size_t searchBegin = 0;
		std::string parsed;
		while (TryExtractQuotedString(value, searchBegin, parsed)) {
			strings.push_back(parsed);
			const std::size_t quoteBegin = value.find_first_of("\"'", searchBegin);
			if (quoteBegin == std::string_view::npos) {
				break;
			}
			const char quote = value[quoteBegin];
			std::size_t quoteEnd = quoteBegin + 1;
			while (quoteEnd < value.size()) {
				if (value[quoteEnd] == '\\') {
					quoteEnd += std::min<std::size_t>(2, value.size() - quoteEnd);
					continue;
				}
				if (value[quoteEnd] == quote) {
					break;
				}
				++quoteEnd;
			}
			searchBegin = quoteEnd < value.size() ? quoteEnd + 1 : value.size();
		}
		return strings;
	}

	bool IsLuaCall(std::string_view line, std::string_view functionName)
	{
		const std::string trimmed = Trim(line);
		if (trimmed.size() <= functionName.size() ||
			trimmed.compare(0, functionName.size(), functionName) != 0) {
			return false;
		}
		const char next = trimmed[functionName.size()];
		return std::isspace(static_cast<unsigned char>(next)) != 0 ||
			next == '(' || next == '{';
	}

	std::string CollectLuaTable(const std::vector<std::string>& lines,
		std::size_t& lineIndex)
	{
		std::string table;
		int braceDepth = 0;
		bool foundOpeningBrace = false;
		bool inString = false;
		char stringQuote = '\0';
		bool escaped = false;

		for (; lineIndex < lines.size(); ++lineIndex) {
			if (!table.empty()) {
				table.push_back('\n');
			}
			table += lines[lineIndex];

			for (const char character : lines[lineIndex]) {
				if (escaped) {
					escaped = false;
					continue;
				}
				if (inString) {
					if (character == '\\') {
						escaped = true;
					} else if (character == stringQuote) {
						inString = false;
					}
					continue;
				}
				if (character == '"' || character == '\'') {
					inString = true;
					stringQuote = character;
				} else if (character == '{') {
					foundOpeningBrace = true;
					++braceDepth;
				} else if (character == '}' && foundOpeningBrace) {
					--braceDepth;
				}
			}

			if (foundOpeningBrace && braceDepth <= 0) {
				break;
			}
		}
		return table;
	}

	PremakeProjectKind ParsePremakeKind(std::string_view value)
	{
		for (std::size_t index = 0; index < IM_ARRAYSIZE(kPremakeProjectKinds); ++index) {
			if (value == kPremakeProjectKinds[index]) {
				return static_cast<PremakeProjectKind>(index);
			}
		}
		return PremakeProjectKind::StaticLib;
	}

	std::vector<ParsedPremakeProject> ParsePremakeProjects(
		const std::filesystem::path& scriptPath, const std::string& source,
		const std::string& inheritedGroupName)
	{
		std::vector<std::string> lines;
		std::istringstream sourceStream(source);
		for (std::string line; std::getline(sourceStream, line);) {
			lines.push_back(std::move(line));
		}

		std::vector<ParsedPremakeProject> projects;
		ParsedPremakeProject currentProject;
		std::string currentGroupName = inheritedGroupName;
		std::string currentFilter;
		bool hasProject = false;
		for (std::size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
			const std::string& line = lines[lineIndex];
			if (IsLuaCall(line, "group")) {
				TryExtractQuotedString(line, std::string_view("group").size(),
					currentGroupName);
				continue;
			}
			if (IsLuaCall(line, "filter")) {
				if (!TryExtractQuotedString(line,
					std::string_view("filter").size(), currentFilter)) {
					currentFilter.clear();
				}
				continue;
			}
			if (IsLuaCall(line, "project")) {
				if (hasProject) {
					projects.push_back(std::move(currentProject));
				}
				currentProject = {};
				currentProject.directoryPath = scriptPath.parent_path();
				currentProject.groupName = currentGroupName;
				TryExtractQuotedString(line, std::string_view("project").size(),
					currentProject.name);
				hasProject = !currentProject.name.empty();
				continue;
			}
			if (!hasProject) {
				continue;
			}
			if (Trim(line) == "-- QFE: framework-layer") {
				currentProject.isFrameworkLayer = true;
				continue;
			}

			std::string value;
			if (IsLuaCall(line, "kind") &&
				TryExtractQuotedString(line, std::string_view("kind").size(), value)) {
				currentProject.kinds.push_back({ currentFilter, value });
				if (Trim(currentFilter).empty()) {
					currentProject.kind = ParsePremakeKind(value);
				}
				continue;
			}
			if (IsLuaCall(line, "location") &&
				TryExtractQuotedString(line, std::string_view("location").size(), value)) {
				std::filesystem::path location = QFE::ConvertString(value);
				if (!location.is_absolute()) {
					location = scriptPath.parent_path() / location;
				}
				currentProject.directoryPath = location;
				continue;
			}

			const bool isIncludeList = IsLuaCall(line, "includedirs") ||
				IsLuaCall(line, "externalincludedirs");
			const bool isDefineList = IsLuaCall(line, "defines");
			const bool isBuildEventList = IsLuaCall(line, "prebuildcommands") ||
				IsLuaCall(line, "postbuildcommands");
			const bool isLinkList = IsLuaCall(line, "links") ||
				IsLuaCall(line, "uses");
			const bool isLibraryDirectoryList = IsLuaCall(line, "libdirs");
			if (!isIncludeList && !isDefineList && !isBuildEventList && !isLinkList &&
				!isLibraryDirectoryList) {
				continue;
			}

			const std::string table = CollectLuaTable(lines, lineIndex);
			const std::vector<std::string> values = ExtractQuotedStrings(table);
			if (isIncludeList) {
				for (const std::string& includePath : values) {
					currentProject.filteredIncludePaths.push_back(
						{ currentFilter, includePath });
					if (Trim(currentFilter).empty()) {
						currentProject.includePaths.push_back(includePath);
					}
				}
			} else if (isDefineList) {
				for (const std::string& define : values) {
					currentProject.defines.push_back({ currentFilter, define });
				}
			} else if (isBuildEventList) {
				auto& destination = IsLuaCall(line, "prebuildcommands")
					? currentProject.preBuildCommands
					: currentProject.postBuildCommands;
				auto& filteredDestination = IsLuaCall(line, "prebuildcommands")
					? currentProject.filteredPreBuildCommands
					: currentProject.filteredPostBuildCommands;
				for (const std::string& command : values) {
					filteredDestination.push_back({ currentFilter, command });
					if (Trim(currentFilter).empty()) {
						destination.push_back(command);
					}
				}
			} else if (isLinkList) {
				for (const std::string& link : values) {
					currentProject.links.push_back({ currentFilter, link });
				}
			} else {
				for (const std::string& directory : values) {
					currentProject.libraryDirectories.push_back(
						{ currentFilter, directory });
				}
			}
		}
		if (hasProject) {
			projects.push_back(std::move(currentProject));
		}
		return projects;
	}

	std::filesystem::path NormalizePath(const std::filesystem::path& path)
	{
		std::error_code error;
		const std::filesystem::path absolutePath =
			std::filesystem::absolute(path, error);
		return (error ? path : absolutePath).lexically_normal();
	}

	std::string ToLowerAscii(std::string value)
	{
		std::transform(value.begin(), value.end(), value.begin(),
			[](unsigned char character) {
				return static_cast<char>(std::tolower(character));
			});
		return value;
	}

	std::string NormalizeGuid(std::string_view value)
	{
		std::string result;
		result.reserve(value.size());
		for (const char character : value) {
			if (character != '{' && character != '}' &&
				std::isspace(static_cast<unsigned char>(character)) == 0) {
				result.push_back(static_cast<char>(
					std::tolower(static_cast<unsigned char>(character))));
			}
		}
		return result;
	}

	std::string NormalizePathKey(const std::filesystem::path& path)
	{
		return ToLowerAscii(NormalizePath(path).generic_string());
	}

	std::vector<std::string> ExtractSolutionQuotedStrings(std::string_view value)
	{
		std::vector<std::string> strings;
		std::size_t position = 0;
		while ((position = value.find('"', position)) != std::string_view::npos) {
			const std::size_t end = value.find('"', position + 1);
			if (end == std::string_view::npos) {
				break;
			}
			strings.emplace_back(value.substr(position + 1, end - position - 1));
			position = end + 1;
		}
		return strings;
	}

	bool ReadTextFile(const std::filesystem::path& path, std::string& source)
	{
		std::ifstream input(path, std::ios::binary);
		if (!input) {
			return false;
		}
		source.assign(std::istreambuf_iterator<char>(input),
			std::istreambuf_iterator<char>());
		return true;
	}

	std::string ExtractXmlElementText(std::string_view source,
		std::string_view elementName)
	{
		const std::string opening = "<" + std::string(elementName);
		const std::size_t openingPosition = source.find(opening);
		if (openingPosition == std::string_view::npos) {
			return {};
		}
		const std::size_t contentBegin = source.find('>', openingPosition);
		if (contentBegin == std::string_view::npos) {
			return {};
		}
		const std::string closing = "</" + std::string(elementName) + ">";
		const std::size_t contentEnd = source.find(closing, contentBegin + 1);
		if (contentEnd == std::string_view::npos) {
			return {};
		}
		return Trim(source.substr(contentBegin + 1,
			contentEnd - contentBegin - 1));
	}

	std::string ExtractXmlAttribute(std::string_view openingTag,
		std::string_view attributeName)
	{
		const std::string prefix = std::string(attributeName) + "=";
		const std::size_t attributePosition = openingTag.find(prefix);
		if (attributePosition == std::string_view::npos) {
			return {};
		}
		const std::size_t quotePosition = attributePosition + prefix.size();
		if (quotePosition >= openingTag.size() ||
			(openingTag[quotePosition] != '"' && openingTag[quotePosition] != '\'')) {
			return {};
		}
		const char quote = openingTag[quotePosition];
		const std::size_t end = openingTag.find(quote, quotePosition + 1);
		if (end == std::string_view::npos) {
			return {};
		}
		return std::string(openingTag.substr(
			quotePosition + 1, end - quotePosition - 1));
	}

	struct ParsedSolutionProject {
		std::string typeGuid;
		std::string name;
		std::filesystem::path relativePath;
		std::string guid;
		bool isSolutionFolder = false;
		std::vector<std::string> dependencies;
	};

	struct ParsedSolution {
		std::vector<ParsedSolutionProject> projects;
		std::unordered_map<std::string, std::string> parentFolderByProject;
		std::vector<std::string> configurations;
	};

	bool ParseSolution(const std::filesystem::path& solutionPath,
		ParsedSolution& solution)
	{
		std::string source;
		if (!ReadTextFile(solutionPath, source)) {
			return false;
		}

		constexpr std::string_view solutionFolderTypeGuid =
			"2150e333-8fdc-42a3-9474-1a3956d46de8";
		std::size_t currentProject = std::numeric_limits<std::size_t>::max();
		bool inProjectDependencies = false;
		bool inNestedProjects = false;
		bool inSolutionConfigurations = false;

		std::istringstream stream(source);
		for (std::string line; std::getline(stream, line);) {
			const std::string trimmed = Trim(line);
			if (trimmed.starts_with("Project(")) {
				const std::vector<std::string> values =
					ExtractSolutionQuotedStrings(trimmed);
				if (values.size() >= 4) {
					ParsedSolutionProject project;
					project.typeGuid = NormalizeGuid(values[0]);
					project.name = values[1];
					project.relativePath = QFE::ConvertString(values[2]);
					project.guid = NormalizeGuid(values[3]);
					project.isSolutionFolder =
						project.typeGuid == solutionFolderTypeGuid;
					solution.projects.push_back(std::move(project));
					currentProject = solution.projects.size() - 1;
				}
				continue;
			}
			if (trimmed == "EndProject") {
				currentProject = std::numeric_limits<std::size_t>::max();
				inProjectDependencies = false;
				continue;
			}
			if (currentProject != std::numeric_limits<std::size_t>::max()) {
				if (trimmed.starts_with("ProjectSection(ProjectDependencies)")) {
					inProjectDependencies = true;
					continue;
				}
				if (trimmed == "EndProjectSection") {
					inProjectDependencies = false;
					continue;
				}
				if (inProjectDependencies) {
					const std::size_t equals = trimmed.find('=');
					if (equals != std::string::npos) {
						const std::string dependency =
							NormalizeGuid(trimmed.substr(0, equals));
						if (!dependency.empty()) {
							solution.projects[currentProject].dependencies.push_back(
								dependency);
						}
					}
				}
				continue;
			}

			if (trimmed.starts_with("GlobalSection(NestedProjects)")) {
				inNestedProjects = true;
				continue;
			}
			if (trimmed.starts_with("GlobalSection(SolutionConfigurationPlatforms)")) {
				inSolutionConfigurations = true;
				continue;
			}
			if (trimmed == "EndGlobalSection") {
				inNestedProjects = false;
				inSolutionConfigurations = false;
				continue;
			}
			const std::size_t equals = trimmed.find('=');
			if (equals == std::string::npos) {
				continue;
			}
			if (inNestedProjects) {
				const std::string child = NormalizeGuid(trimmed.substr(0, equals));
				const std::string parent = NormalizeGuid(trimmed.substr(equals + 1));
				if (!child.empty() && !parent.empty()) {
					solution.parentFolderByProject[child] = parent;
				}
			} else if (inSolutionConfigurations) {
				const std::string configurationAndPlatform =
					Trim(trimmed.substr(0, equals));
				const std::size_t separator = configurationAndPlatform.find('|');
				const std::string configuration = Trim(
					configurationAndPlatform.substr(0, separator));
				if (!configuration.empty() && std::find(solution.configurations.begin(),
					solution.configurations.end(), configuration) ==
					solution.configurations.end()) {
					solution.configurations.push_back(configuration);
				}
			}
		}
		return !solution.projects.empty();
	}

	struct ParsedVisualStudioProject {
		struct ConfigurationSettings {
			std::string includePaths;
			std::string defines;
		};
		PremakeProjectKind kind = PremakeProjectKind::StaticLib;
		std::vector<std::string> referencedProjectGuids;
		std::vector<std::filesystem::path> referencedProjectPaths;
		std::unordered_map<std::string, ConfigurationSettings>
			configurationSettings;
	};

	void ReplaceAll(std::string& value, std::string_view token,
		std::string_view replacement)
	{
		std::size_t position = 0;
		while ((position = value.find(token, position)) != std::string::npos) {
			value.replace(position, token.size(), replacement);
			position += replacement.size();
		}
	}

	std::string DecodeXmlEntities(std::string value)
	{
		ReplaceAll(value, "&quot;", "\"");
		ReplaceAll(value, "&apos;", "'");
		ReplaceAll(value, "&lt;", "<");
		ReplaceAll(value, "&gt;", ">");
		ReplaceAll(value, "&amp;", "&");
		return value;
	}

	std::vector<std::string> SplitMsBuildList(std::string_view value)
	{
		std::vector<std::string> values;
		std::size_t begin = 0;
		while (begin <= value.size()) {
			const std::size_t end = value.find(';', begin);
			const std::string item = Trim(value.substr(begin,
				end == std::string_view::npos ? value.size() - begin : end - begin));
			if (!item.empty()) {
				values.push_back(item);
			}
			if (end == std::string_view::npos) {
				break;
			}
			begin = end + 1;
		}
		return values;
	}

	std::string JoinImportedValues(const std::vector<std::string>& values)
	{
		std::string result;
		for (const std::string& value : values) {
			if (!result.empty()) {
				result.push_back('\n');
			}
			result += value;
		}
		return result;
	}

	std::string ExtractConfigurationFromCondition(std::string condition)
	{
		condition = DecodeXmlEntities(std::move(condition));
		const std::size_t equals = condition.find("==");
		if (equals == std::string::npos) {
			return {};
		}
		std::string value = Trim(condition.substr(equals + 2));
		if (value.empty()) {
			return {};
		}
		if (value.front() == '\'' || value.front() == '"') {
			const char quote = value.front();
			const std::size_t end = value.find(quote, 1);
			value = end == std::string::npos
				? value.substr(1)
				: value.substr(1, end - 1);
		} else {
			const std::size_t end = value.find_first_of(" \t");
			value = value.substr(0, end);
		}
		const std::size_t platformSeparator = value.find('|');
		return Trim(value.substr(0, platformSeparator));
	}

	std::string ImportMsBuildIncludePaths(std::string value,
		const std::filesystem::path& projectDirectory,
		const std::filesystem::path& solutionDirectory)
	{
		value = DecodeXmlEntities(std::move(value));
		const std::string projectDirectoryValue =
			NormalizePath(projectDirectory).generic_string() + "/";
		const std::string solutionDirectoryValue =
			NormalizePath(solutionDirectory).generic_string() + "/";
		ReplaceAll(value, "$(ProjectDir)", projectDirectoryValue);
		ReplaceAll(value, "$(SolutionDir)", solutionDirectoryValue);

		std::vector<std::string> importedPaths;
		std::unordered_set<std::string> seen;
		for (std::string pathValue : SplitMsBuildList(value)) {
			if (pathValue == "%(AdditionalIncludeDirectories)" ||
				pathValue.find("$(") != std::string::npos ||
				pathValue.find("%(") != std::string::npos) {
				continue;
			}
			if (pathValue.size() >= 2 && pathValue.front() == '"' &&
				pathValue.back() == '"') {
				pathValue = pathValue.substr(1, pathValue.size() - 2);
			}
			std::filesystem::path path = QFE::ConvertString(pathValue);
			if (!path.is_absolute()) {
				path = projectDirectory / path;
			}
			pathValue = NormalizePath(path).generic_string();
			if (seen.insert(ToLowerAscii(pathValue)).second) {
				importedPaths.push_back(std::move(pathValue));
			}
		}
		return JoinImportedValues(importedPaths);
	}

	std::string ImportMsBuildDefines(std::string value)
	{
		value = DecodeXmlEntities(std::move(value));
		std::vector<std::string> importedDefines;
		std::unordered_set<std::string> seen;
		for (std::string define : SplitMsBuildList(value)) {
			if (define == "%(PreprocessorDefinitions)" ||
				define.find("%(") != std::string::npos) {
				continue;
			}
			if (seen.insert(define).second) {
				importedDefines.push_back(std::move(define));
			}
		}
		return JoinImportedValues(importedDefines);
	}

	ParsedVisualStudioProject ParseVisualStudioProject(
		const std::filesystem::path& projectPath,
		const std::filesystem::path& solutionDirectory)
	{
		ParsedVisualStudioProject project;
		std::string source;
		if (!ReadTextFile(projectPath, source)) {
			return project;
		}

		const std::string configurationType =
			ToLowerAscii(ExtractXmlElementText(source, "ConfigurationType"));
		if (configurationType == "dynamiclibrary") {
			project.kind = PremakeProjectKind::SharedLib;
		} else if (configurationType == "application") {
			const std::string subsystem =
				ToLowerAscii(ExtractXmlElementText(source, "SubSystem"));
			project.kind = subsystem == "windows"
				? PremakeProjectKind::WindowedApp
				: PremakeProjectKind::ConsoleApp;
		} else if (configurationType == "utility" ||
			configurationType == "makefile") {
			project.kind = PremakeProjectKind::Utility;
		}

		constexpr std::string_view definitionGroupOpening =
			"<ItemDefinitionGroup";
		constexpr std::string_view definitionGroupClosing =
			"</ItemDefinitionGroup>";
		std::size_t definitionPosition = 0;
		while ((definitionPosition = source.find(definitionGroupOpening,
			definitionPosition)) != std::string::npos) {
			const std::size_t openingEnd = source.find('>', definitionPosition);
			if (openingEnd == std::string::npos) {
				break;
			}
			const std::size_t closing = source.find(
				definitionGroupClosing, openingEnd + 1);
			if (closing == std::string::npos) {
				break;
			}
			const std::string_view openingTag(source.data() + definitionPosition,
				openingEnd - definitionPosition + 1);
			const std::string configuration = ExtractConfigurationFromCondition(
				ExtractXmlAttribute(openingTag, "Condition"));
			if (!configuration.empty()) {
				const std::string_view body(source.data() + openingEnd + 1,
					closing - openingEnd - 1);
				const std::size_t compileBegin = body.find("<ClCompile>");
				const std::size_t compileEnd = body.find("</ClCompile>");
				if (compileBegin != std::string_view::npos &&
					compileEnd != std::string_view::npos &&
					compileBegin < compileEnd) {
					const std::string_view compileSettings(
						body.data() + compileBegin,
						compileEnd + std::string_view("</ClCompile>").size() -
						compileBegin);
					auto& settings = project.configurationSettings[configuration];
					settings.includePaths = ImportMsBuildIncludePaths(
						ExtractXmlElementText(compileSettings,
							"AdditionalIncludeDirectories"),
						projectPath.parent_path(), solutionDirectory);
					settings.defines = ImportMsBuildDefines(
						ExtractXmlElementText(compileSettings,
							"PreprocessorDefinitions"));
				}
			}
			definitionPosition = closing + definitionGroupClosing.size();
		}

		constexpr std::string_view openingName = "<ProjectReference";
		constexpr std::string_view closingName = "</ProjectReference>";
		std::size_t position = 0;
		while ((position = source.find(openingName, position)) != std::string::npos) {
			const std::size_t openingEnd = source.find('>', position);
			if (openingEnd == std::string::npos) {
				break;
			}
			const std::size_t closing = source.find(closingName, openingEnd + 1);
			if (closing == std::string::npos) {
				break;
			}
			const std::string_view openingTag(source.data() + position,
				openingEnd - position + 1);
			const std::string include = ExtractXmlAttribute(openingTag, "Include");
			if (!include.empty()) {
				project.referencedProjectPaths.push_back(NormalizePath(
					projectPath.parent_path() / QFE::ConvertString(include)));
			}
			const std::string_view body(source.data() + openingEnd + 1,
				closing - openingEnd - 1);
			const std::string guid = NormalizeGuid(
				ExtractXmlElementText(body, "Project"));
			if (!guid.empty()) {
				project.referencedProjectGuids.push_back(guid);
			}
			position = closing + closingName.size();
		}
		return project;
	}

	std::string GetSolutionFolderPath(const std::string& projectGuid,
		const ParsedSolution& solution,
		const std::unordered_map<std::string, const ParsedSolutionProject*>&
			projectsByGuid)
	{
		std::vector<std::string> names;
		std::unordered_set<std::string> visited;
		std::string child = projectGuid;
		while (visited.insert(child).second) {
			const auto parent = solution.parentFolderByProject.find(child);
			if (parent == solution.parentFolderByProject.end()) {
				break;
			}
			const auto folder = projectsByGuid.find(parent->second);
			if (folder == projectsByGuid.end() || !folder->second->isSolutionFolder) {
				break;
			}
			names.push_back(folder->second->name);
			child = parent->second;
		}
		std::reverse(names.begin(), names.end());
		std::string path;
		for (const std::string& name : names) {
			if (!path.empty()) {
				path.push_back('/');
			}
			path += name;
		}
		return path;
	}

	std::filesystem::path GetProjectGeneratorDataDirectory()
	{
		std::vector<std::filesystem::path> candidates;
		auto addCandidatesForRoot = [&candidates](const std::filesystem::path& root) {
			candidates.push_back(root / "data");
			candidates.push_back(root / "tools/project-generator/data");
			candidates.push_back(root / "project/tools/project-generator/data");
		};
		auto addAncestors = [&addCandidatesForRoot](std::filesystem::path path) {
			path = NormalizePath(path);
			for (int depth = 0; depth < 8 && !path.empty(); ++depth) {
				addCandidatesForRoot(path);
				const std::filesystem::path parent = path.parent_path();
				if (parent == path) {
					break;
				}
				path = parent;
			}
		};

		std::error_code error;
		addAncestors(std::filesystem::current_path(error));

		// Visual Studio starts in SolutionDir, while the executable starts in
		// generated/outputs/...; search both locations.
		wchar_t modulePath[MAX_PATH] = {};
		const DWORD modulePathLength = GetModuleFileNameW(
			nullptr, modulePath, static_cast<DWORD>(std::size(modulePath)));
		if (modulePathLength != 0) {
			addAncestors(std::filesystem::path(modulePath).parent_path());
		}

		for (const std::filesystem::path& candidate : candidates) {
			error.clear();
			if (std::filesystem::is_directory(candidate, error)) {
				return candidate;
			}
		}

		const std::filesystem::path currentPath =
			NormalizePath(std::filesystem::current_path(error));
		if (currentPath.filename() == "project") {
			return currentPath / "tools/project-generator/data";
		}
		return currentPath / "project/tools/project-generator/data";
	}

	bool TryGetDofilePath(std::string_view line, std::filesystem::path& path)
	{
		const std::size_t dofilePosition = line.find("dofile");
		const std::size_t rootPosition = line.find("_root", dofilePosition);
		if (dofilePosition == std::string_view::npos ||
			rootPosition == std::string_view::npos ||
			line.find("path.join", dofilePosition) == std::string_view::npos) {
			return false;
		}

		std::string includedPath;
		if (!TryExtractQuotedString(line, rootPosition + std::string_view("_root").size(),
			includedPath)) {
			return false;
		}
		path = QFE::ConvertString(includedPath);
		return true;
	}

	void LoadPremakeFileRecursive(const std::filesystem::path& scriptPath,
		std::vector<ParsedPremakeProject>& projects,
		std::unordered_set<std::string>& visitedFiles,
		std::size_t& missingIncludeCount,
		const std::string& inheritedGroupName)
	{
		const std::filesystem::path normalizedPath = NormalizePath(scriptPath);
		const std::string visitedKey = normalizedPath.generic_string();
		if (!visitedFiles.insert(visitedKey).second) {
			return;
		}

		std::ifstream input(normalizedPath, std::ios::binary);
		if (!input) {
			++missingIncludeCount;
			return;
		}
		const std::string source(
			(std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());

		std::vector<ParsedPremakeProject> parsedProjects =
			ParsePremakeProjects(normalizedPath, source, inheritedGroupName);
		projects.insert(projects.end(),
			std::make_move_iterator(parsedProjects.begin()),
			std::make_move_iterator(parsedProjects.end()));

		std::string currentGroupName = inheritedGroupName;
		std::istringstream sourceStream(source);
		for (std::string line; std::getline(sourceStream, line);) {
			if (IsLuaCall(line, "group")) {
				TryExtractQuotedString(line, std::string_view("group").size(),
					currentGroupName);
				continue;
			}
			std::filesystem::path includePath;
			if (!TryGetDofilePath(line, includePath)) {
				continue;
			}
			const std::filesystem::path resolvedPath =
				normalizedPath.parent_path() / includePath;
			std::error_code error;
			if (!std::filesystem::is_regular_file(resolvedPath, error)) {
				++missingIncludeCount;
				continue;
			}
			LoadPremakeFileRecursive(resolvedPath, projects, visitedFiles,
				missingIncludeCount, currentGroupName);
		}
	}

	std::string JoinLines(const std::vector<std::string>& values)
	{
		std::string result;
		for (const std::string& value : values) {
			const std::string trimmed = Trim(value);
			if (trimmed.empty()) {
				continue;
			}
			if (!result.empty()) {
				result.push_back('\n');
			}
			result += trimmed;
		}
		return result;
	}

	std::vector<std::string> SplitLines(const std::string& value)
	{
		std::vector<std::string> lines;
		std::istringstream stream(value);
		for (std::string line; std::getline(stream, line);) {
			lines.push_back(Trim(line));
		}
		return lines;
	}

	std::string EscapeLuaString(std::string_view value)
	{
		std::string escaped;
		for (const char character : value) {
			switch (character) {
			case '\\':
				escaped += "\\\\";
				break;
			case '"':
				escaped += "\\\"";
				break;
			case '\r':
				break;
			case '\n':
				escaped += "\\n";
				break;
			default:
				escaped.push_back(character);
				break;
			}
		}
		return escaped;
	}

	void AppendLine(std::string& destination, const std::string& value)
	{
		const std::string trimmed = Trim(value);
		if (trimmed.empty()) {
			return;
		}
		if (!destination.empty()) {
			destination.push_back('\n');
		}
		destination += trimmed;
	}

	PremakeConfigurationSettings MakeDefaultCommonConfiguration(
		const std::string& name, const PremakeCommonSettings& legacy)
	{
		PremakeConfigurationSettings settings;
		settings.architecture = legacy.architecture;
		settings.cppDialect = legacy.cppDialect;
		settings.staticRuntime = legacy.staticRuntime;
		settings.flags = legacy.flags;
		settings.buildOptions = legacy.buildOptions;
		settings.debugDirectory = legacy.debugDirectory;
		settings.includePaths = legacy.includePaths;
		settings.defines = legacy.defines;
		if (Trim(settings.includePaths).empty()) {
			settings.includePaths =
				"engine\n"
				"engine/core\n"
				"externals\n"
				"externals/imgui\n"
				"externals/assimp\n"
				"externals/assimp/upstream/include\n"
				"externals/imgui/imgui-node-editor-0.9.3";
		}

		if (name == "Debug") {
			settings.runtime = "Debug";
			settings.optimize = "Off";
			settings.symbols = "On";
			AppendLine(settings.defines,
				"_DEBUG\nQFE_OPTIMIZE_OFF\nQFE_MODE_DEBUG\nUSE_IMGUI");
		} else if (name == "Development") {
			settings.runtime = "Release";
			settings.optimize = "Off";
			settings.symbols = "On";
			AppendLine(settings.defines,
				"NDEBUG\nQFE_OPTIMIZE_OFF\nQFE_MODE_DEVELOPMENT\nUSE_IMGUI");
		} else if (name == "Release") {
			settings.runtime = "Release";
			settings.optimize = "On";
			settings.symbols = "Off";
			AppendLine(settings.defines,
				"NDEBUG\nQFE_OPTIMIZE_ON\nQFE_MODE_RELEASE\nNO_IMGUI");
		}
		return settings;
	}

	bool IsConfigurationFilterFor(std::string_view filter,
		std::string_view configuration)
	{
		const std::string normalized = Trim(filter);
		const std::string needle = "configurations:" + std::string(configuration);
		return normalized == needle ||
			normalized.find(needle + " ") != std::string::npos ||
			normalized.find(" or " + needle) != std::string::npos;
	}
}

ProjectGenerator::~ProjectGenerator()
{
	Shutdown();
}

void QFE::APPLICATION::ProjectGenerator::EnsureConfigurationData()
{
	std::vector<std::string> configurations =
		SplitLines(commonPremakeSettings_.configurations);
	configurations.erase(
		std::remove_if(configurations.begin(), configurations.end(),
			[](const std::string& value) { return value.empty(); }),
		configurations.end());
	std::vector<std::string> uniqueConfigurations;
	for (const std::string& configuration : configurations) {
		if (std::find(uniqueConfigurations.begin(), uniqueConfigurations.end(),
			configuration) == uniqueConfigurations.end()) {
			uniqueConfigurations.push_back(configuration);
		}
	}
	if (uniqueConfigurations.empty()) {
		uniqueConfigurations = { "Debug", "Development", "Release" };
	}
	commonPremakeSettings_.configurations = JoinLines(uniqueConfigurations);

	for (const std::string& configuration : uniqueConfigurations) {
		if (!commonPremakeSettings_.configurationSettings.contains(configuration)) {
			commonPremakeSettings_.configurationSettings.emplace(configuration,
				MakeDefaultCommonConfiguration(configuration,
					commonPremakeSettings_));
		}
		for (ProjectNode& node : nodes_) {
			if (node.configurationSettings.contains(configuration)) {
				continue;
			}
			ProjectConfigurationSettings settings;
			settings.kind = node.kind;
			settings.includePaths = node.includePaths;
			settings.preBuildEvent = node.preBuildEvent;
			settings.postBuildEvent = node.postBuildEvent;
			for (const ProjectNode::ExternalLink& link : node.externalLinks) {
				if (Trim(link.filter).empty() ||
					IsConfigurationFilterFor(link.filter, configuration)) {
					AppendLine(settings.externalLinks, link.name);
				}
			}
			for (const ProjectNode::LibraryDirectory& directory :
				node.libraryDirectories) {
				if (Trim(directory.filter).empty() ||
					IsConfigurationFilterFor(directory.filter, configuration)) {
					AppendLine(settings.libraryDirectories, directory.path);
				}
			}
			node.configurationSettings.emplace(configuration,
				std::move(settings));
		}
	}
}

void QFE::APPLICATION::ProjectGenerator::AddConfiguration(
	const std::string& name)
{
	const std::string trimmedName = Trim(name);
	if (trimmedName.empty()) {
		return;
	}
	EnsureConfigurationData();
	std::vector<std::string> configurations =
		SplitLines(commonPremakeSettings_.configurations);
	if (std::find(configurations.begin(), configurations.end(), trimmedName) !=
		configurations.end()) {
		premakeStatus_ = "Configuration already exists: " + trimmedName;
		return;
	}

	PremakeConfigurationSettings commonSettings =
		MakeDefaultCommonConfiguration(trimmedName, commonPremakeSettings_);
	if (!configurations.empty()) {
		commonSettings = commonPremakeSettings_.configurationSettings.at(
			configurations.front());
	}
	commonPremakeSettings_.configurationSettings[trimmedName] = commonSettings;
	for (ProjectNode& node : nodes_) {
		ProjectConfigurationSettings settings;
		if (!configurations.empty()) {
			settings = node.configurationSettings.at(configurations.front());
		}
		node.configurationSettings[trimmedName] = std::move(settings);
	}
	configurations.push_back(trimmedName);
	commonPremakeSettings_.configurations = JoinLines(configurations);
	premakeStatus_ = "Added configuration: " + trimmedName;
}

void QFE::APPLICATION::ProjectGenerator::RemoveConfiguration(
	const std::string& name)
{
	std::vector<std::string> configurations =
		SplitLines(commonPremakeSettings_.configurations);
	if (configurations.size() <= 1) {
		premakeStatus_ = "At least one configuration is required.";
		return;
	}
	configurations.erase(
		std::remove(configurations.begin(), configurations.end(), name),
		configurations.end());
	commonPremakeSettings_.configurations = JoinLines(configurations);
	commonPremakeSettings_.configurationSettings.erase(name);
	for (ProjectNode& node : nodes_) {
		node.configurationSettings.erase(name);
	}
	premakeStatus_ = "Removed configuration: " + name;
}

void QFE::APPLICATION::ProjectGenerator::Initialize() {
	Shutdown();
	directoryManager_.Initialize();
	EnsureConfigurationData();

	nodeEditorFramework_.Initialize();
	if (nodeEditorFramework_.IsInitialized()) {
		auto& style = nodeEditorFramework_.GetStyle();
		style.SourceDirection = ImVec2(1.0f, 0.0f);
		style.TargetDirection = ImVec2(-1.0f, 0.0f);
	}

	QFE::FRAMEWORK::NodeEditorFramework::Callbacks callbacks;
	callbacks.canCreateLink = [this](
		QFE::FRAMEWORK::NodeEditorFramework::PinId firstPinId,
		QFE::FRAMEWORK::NodeEditorFramework::PinId secondPinId) {
		std::uint64_t firstNodeId = 0;
		std::uint64_t secondNodeId = 0;
		bool firstIsOutput = false;
		bool secondIsOutput = false;
		const bool valid =
			TryGetNodeForPin(firstPinId, firstNodeId, firstIsOutput) &&
			TryGetNodeForPin(secondPinId, secondNodeId, secondIsOutput) &&
			firstIsOutput != secondIsOutput;
		const std::uint64_t sourceNodeId = firstIsOutput
			? firstNodeId
			: secondNodeId;
		const std::uint64_t targetNodeId = firstIsOutput
			? secondNodeId
			: firstNodeId;
		return valid && sourceNodeId != targetNodeId &&
			!LinkExists(sourceNodeId, targetNodeId) &&
			!WouldCreateCycle(sourceNodeId, targetNodeId);
	};
	callbacks.onLinkCreated = [this](
		QFE::FRAMEWORK::NodeEditorFramework::PinId firstPinId,
		QFE::FRAMEWORK::NodeEditorFramework::PinId secondPinId) {
		std::uint64_t firstNodeId = 0;
		std::uint64_t secondNodeId = 0;
		bool firstIsOutput = false;
		bool secondIsOutput = false;
		if (!TryGetNodeForPin(firstPinId, firstNodeId, firstIsOutput) ||
			!TryGetNodeForPin(secondPinId, secondNodeId, secondIsOutput) ||
			firstIsOutput == secondIsOutput) {
			return;
		}
		const std::uint64_t sourceNodeId = firstIsOutput
			? firstNodeId
			: secondNodeId;
		const std::uint64_t targetNodeId = firstIsOutput
			? secondNodeId
			: firstNodeId;
		links_.push_back({ nextLinkId_++, sourceNodeId, targetNodeId });
		SimplifyDependencyLinks();
	};
	callbacks.onLinkDeleted = [this](
		QFE::FRAMEWORK::NodeEditorFramework::LinkId editorLinkId) {
		const std::uint64_t linkId = DecodeNodeEditorLinkId(editorLinkId);
		links_.erase(
			std::remove_if(
				links_.begin(), links_.end(),
				[linkId](const ProjectLink& link) { return link.id == linkId; }),
			links_.end());
	};
	callbacks.onNodeDeleted = [this](
		QFE::FRAMEWORK::NodeEditorFramework::NodeId editorNodeId) {
		pendingNodeRemovalId_ = DecodeNodeEditorNodeId(editorNodeId);
	};
	callbacks.onSelectionChanged = [this](
		const std::vector<QFE::FRAMEWORK::NodeEditorFramework::NodeId>&
			selectedEditorNodes,
		const std::vector<QFE::FRAMEWORK::NodeEditorFramework::LinkId>&
			selectedEditorLinks) {
		HandleSelectionChanged(selectedEditorNodes, selectedEditorLinks);
	};
	nodeEditorFramework_.SetCallbacks(std::move(callbacks));
}

void ProjectGenerator::Shutdown()
{
	nodeEditorFramework_.Shutdown();
}

void ProjectGenerator::Update() {
	directoryManager_.Update();
	if (directoryRefreshPending_ &&
		directoryManager_.GetScanState() != DirectoryScanState::Scanning) {
		const std::string rootDirectory = directoryManager_.GetLootDirectory();
		directoryRefreshPending_ =
			!directoryManager_.SetLootDirectory(rootDirectory);
	}
}

void ProjectGenerator::Draw(const ProjectGeneratorSystemCore& coreSystem) {
    // 1. Configure the full-screen host window without title or movement controls.
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    // 2. Fit the host window to the main viewport.
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    // 3. Remove padding so the dock space reaches the viewport edges.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    // 4. Begin the transparent host window.
    ImGui::Begin("MainDockSpaceWindow", nullptr, window_flags);

    // Restore the style variables.
    ImGui::PopStyleVar(3);

    // 5. Create the dock space.
    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable) {
        ImGuiID dockspace_id = ImGui::GetID("MyMainDockSpace");
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);
    }

	// Draw the main menu bar.
	MainMenuBar(coreSystem);

    // End MainDockSpaceWindow.
	ImGui::End();

	// Draw the main window.
	MainWindow(coreSystem);
	// Draw the node editor window.
	NodeEditorWindow();
	// Draw the selected node's settings.
	NodeSettingsWindow();
	// Draw the selected link's settings.
	LinkSettingsWindow();
	// Draw the selected group's settings.
	GroupSettingsWindow();
	// Draw shared root Premake settings.
	CommonPremakeSettingsWindow();
}

void QFE::APPLICATION::ProjectGenerator::MainMenuBar(
	const ProjectGeneratorSystemCore& coreSystem)
{
	EnsureConfigurationData();
	static std::string newConfigurationName;
	static std::string configurationPendingRemoval;
	bool openAddConfigurationPopup = false;
	bool openRemoveConfigurationPopup = false;
	ImGui::BeginMenuBar();

	    if(ImGui::BeginMenu("File"))
    {
        if(ImGui::MenuItem("Open Root Directory"))
        {
			SelectRootDirectory(coreSystem);
        }

        if (ImGui::MenuItem(
			"Load Root Premake", nullptr, false,
			!directoryManager_.GetLootDirectory().empty())) {
			LoadRootPremake();
		}
		if (ImGui::MenuItem("Load Visual Studio Solution...")) {
			LoadSolution(coreSystem);
		}
		if (ImGui::MenuItem(
			"Generate Premake Hierarchy", nullptr, false, !nodes_.empty())) {
			GenerateCentralPremake();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Save Configuration As...")) {
			SaveConfiguration(coreSystem);
		}
		if (ImGui::MenuItem("Load Configuration...")) {
			LoadConfiguration(coreSystem);
		}

        ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Edit"))
	{
		if (ImGui::MenuItem("Common Premake Settings...")) {
			commonPremakeSettingsOpen_ = true;
		}
		if (ImGui::MenuItem("Global Defines...")) {
			commonPremakeSettingsOpen_ = true;
		}
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Configurations"))
	{
		if (ImGui::MenuItem("Add...")) {
			newConfigurationName.clear();
			openAddConfigurationPopup = true;
		}
		if (ImGui::BeginMenu("Remove")) {
			const std::vector<std::string> configurations =
				SplitLines(commonPremakeSettings_.configurations);
			for (const std::string& configuration : configurations) {
				if (ImGui::MenuItem(configuration.c_str(), nullptr, false,
					configurations.size() > 1)) {
					configurationPendingRemoval = configuration;
					openRemoveConfigurationPopup = true;
				}
			}
			ImGui::EndMenu();
		}
		ImGui::Separator();
		ImGui::TextDisabled("Current configurations");
		for (const std::string& configuration :
			SplitLines(commonPremakeSettings_.configurations)) {
			ImGui::MenuItem(configuration.c_str(), nullptr, false, false);
		}
		ImGui::EndMenu();
	}
	ImGui::EndMenuBar();
	if (openAddConfigurationPopup) {
		ImGui::OpenPopup("Add Configuration");
	}
	if (openRemoveConfigurationPopup) {
		ImGui::OpenPopup("Remove Configuration");
	}

	if (ImGui::BeginPopupModal("Add Configuration", nullptr,
		ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::TextUnformatted("Configuration name");
		ImGui::SetNextItemWidth(280.0f);
		const bool submitted = ImGui::InputText("##NewConfigurationName",
			&newConfigurationName, ImGuiInputTextFlags_EnterReturnsTrue);
		if ((submitted || ImGui::Button("Add")) &&
			!Trim(newConfigurationName).empty()) {
			AddConfiguration(newConfigurationName);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel")) {
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	if (ImGui::BeginPopupModal("Remove Configuration", nullptr,
		ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::Text("Remove configuration '%s'?",
			configurationPendingRemoval.c_str());
		if (ImGui::Button("Remove")) {
			RemoveConfiguration(configurationPendingRemoval);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel")) {
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

void QFE::APPLICATION::ProjectGenerator::MainWindow(
	const ProjectGeneratorSystemCore& coreSystem)
{
	ImGui::SetNextWindowSize(ImVec2(480.0f, 640.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(
		ImVec2(360.0f, 240.0f), ImVec2(FLT_MAX, FLT_MAX));
	ImGui::Begin("Main Window");
	ImGui::Text("Welcome to the Project Generator!");
	ImGui::Text("Root Directory: %s", directoryManager_.GetLootDirectory().c_str());
	if (ImGui::Button("Change Root Directory")) {
		SelectRootDirectory(coreSystem);
	}

	const char* scanState = "Idle";
	switch (directoryManager_.GetScanState()) {
	case DirectoryScanState::Scanning:
		scanState = "Scanning...";
		break;
	case DirectoryScanState::Ready:
		scanState = "Ready";
		break;
	case DirectoryScanState::Failed:
		scanState = "Failed";
		break;
	case DirectoryScanState::Idle:
	default:
		break;
	}
	ImGui::Text("Directory scan: %s", scanState);
	ImGui::Separator();

	const auto& directories = directoryManager_.GetDirectories();
	if (!directories.empty()) {
		if (ImGui::Button("Add All Directories as Nodes")) {
			AddAllDirectoryNodes();
		}
		ImGui::SameLine();
		if (ImGui::Button("Arrange Left to Right")) {
			ArrangeNodesLeftToRight();
		}
	}
	if (!premakeStatus_.empty()) {
		ImGui::TextWrapped("Status: %s", premakeStatus_.c_str());
	}
	if (selectedNodeId_ != 0 && ImGui::Button("Open Selected Node Settings")) {
		nodeSettingsOpen_ = true;
	}

	if (ImGui::BeginChild("DirectoryList", ImVec2(0.0f, 0.0f), true)) {
		if (directories.empty()) {
			ImGui::TextUnformatted(
				directoryManager_.GetScanState() == DirectoryScanState::Scanning
					? "Scanning directories..."
					: "No subdirectories found.");
		} else {
			std::size_t index = 0;
			DrawDirectoryTree(directories, index, 0);
		}
	}
	ImGui::EndChild();
	ImGui::End();
}

void QFE::APPLICATION::ProjectGenerator::SelectRootDirectory(
	const ProjectGeneratorSystemCore& coreSystem)
{
	if (coreSystem.windowManager == nullptr) {
		premakeStatus_ = "Window manager is not available.";
		return;
	}
	std::wstring selectedDirectory;
	if (!QFE::FRAMEWORK::RequestGetDirectoryPathFromUser(
		*coreSystem.windowManager, L"Select a project root directory",
		selectedDirectory)) {
		return;
	}

	const std::filesystem::path selectedRoot =
		NormalizePath(QFE::ConvertString(selectedDirectory));
	std::error_code error;
	if (!std::filesystem::is_directory(selectedRoot, error)) {
		premakeStatus_ = "The selected path is not a directory.";
		return;
	}

	const std::string selectedDirectoryString =
		QFE::ConvertString(selectedRoot.wstring());
	if (!directoryManager_.SetLootDirectory(selectedDirectoryString)) {
		premakeStatus_ = "Could not start scanning the selected root directory.";
		return;
	}

	// Changing the root refreshes directories while preserving the graph.
	std::error_code premakeError;
	const bool hasRootPremake = std::filesystem::is_regular_file(
		selectedRoot / "premake5.lua", premakeError);
	premakeStatus_ = hasRootPremake
		? "Root directory changed. Existing nodes were kept. Use Load Root Premake to import it."
		: "Root directory changed. Existing nodes were kept; add projects or generate Premake.";
}

void QFE::APPLICATION::ProjectGenerator::DrawDirectoryTree(
	const std::vector<DirectoryEntry>& directories,
	std::size_t& index,
	std::uint32_t depth)
{
	while (index < directories.size()) {
		if (directories[index].depth < depth) {
			return;
		}
		if (directories[index].depth > depth) {
			++index;
			continue;
		}

		const DirectoryEntry& directory = directories[index];
		const bool hasChildren = index + 1 < directories.size() &&
			directories[index + 1].depth > depth;
		const std::string relativePath =
			QFE::ConvertString(directory.relativePath.wstring());
		const std::string treeId = "Directory##" + relativePath;
		const ImGuiTreeNodeFlags treeFlags = hasChildren
			? ImGuiTreeNodeFlags_None
			: ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
		const bool isOpen = ImGui::TreeNodeEx(
			treeId.c_str(), treeFlags, "%s", directory.name.c_str());
		if (ImGui::IsItemHovered() &&
			ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
			const std::wstring directoryPath = directory.absolutePath.wstring();
			const HINSTANCE result = ShellExecuteW(
				nullptr, L"open", directoryPath.c_str(), nullptr,
				nullptr, SW_SHOWNORMAL);
			if (reinterpret_cast<INT_PTR>(result) <= 32) {
				premakeStatus_ = "Could not open the selected directory in Explorer.";
			}
		}

		ImGui::SameLine();
		if (HasNodeForDirectory(directory.absolutePath)) {
			ImGui::TextDisabled("[Added]");
		} else {
			const std::string addButtonId = "Add Node##" + relativePath;
			if (ImGui::SmallButton(addButtonId.c_str())) {
				AddNodeForDirectory(directory);
			}
		}

		++index;
		if (!hasChildren) {
			continue;
		}

		if (isOpen) {
			DrawDirectoryTree(directories, index, depth + 1);
			ImGui::TreePop();
		} else {
			while (index < directories.size() && directories[index].depth > depth) {
				++index;
			}
		}
	}
}

void QFE::APPLICATION::ProjectGenerator::AddNodeForDirectory(
	const DirectoryEntry& directory, bool placeAtVisibleCenter)
{
	if (HasNodeForDirectory(directory.absolutePath)) {
		return;
	}

	ProjectNode node;
	node.id = nextNodeId_++;
	node.name = directory.name;
	node.projectName = directory.name;
	node.directoryPath = directory.absolutePath;
	if (placeAtVisibleCenter && nodeEditorVisibleCenterInitialized_) {
		// SetNodePosition uses the node's top-left canvas coordinate.  Leave a
		// small offset so the new node itself, rather than its corner, is near
		// the center of the currently visible canvas.
		node.initialPosition = ImVec2(
			nodeEditorVisibleCenter_.x - 100.0f,
			nodeEditorVisibleCenter_.y - 50.0f);
	} else {
		node.initialPosition = ImVec2(
			static_cast<float>(directory.depth) * 260.0f,
			static_cast<float>(nodes_.size()) * 180.0f);
	}
	nodes_.emplace_back(std::move(node));
	EnsureConfigurationData();
}

void QFE::APPLICATION::ProjectGenerator::AddAllDirectoryNodes()
{
	for (const DirectoryEntry& directory : directoryManager_.GetDirectories()) {
		AddNodeForDirectory(directory, false);
	}
}

bool QFE::APPLICATION::ProjectGenerator::HasNodeForDirectory(
	const std::filesystem::path& directoryPath) const
{
	const std::filesystem::path normalizedPath = directoryPath.lexically_normal();
	return std::any_of(
		nodes_.begin(), nodes_.end(),
		[&normalizedPath](const ProjectNode& node) {
			return node.directoryPath.lexically_normal() == normalizedPath;
		});
}

ProjectNode* QFE::APPLICATION::ProjectGenerator::FindNode(std::uint64_t nodeId)
{
	const auto node = std::find_if(
		nodes_.begin(), nodes_.end(),
		[nodeId](const ProjectNode& value) { return value.id == nodeId; });
	return node == nodes_.end() ? nullptr : &(*node);
}

ProjectLink* QFE::APPLICATION::ProjectGenerator::FindLink(std::uint64_t linkId)
{
	const auto link = std::find_if(
		links_.begin(), links_.end(),
		[linkId](const ProjectLink& value) { return value.id == linkId; });
	return link == links_.end() ? nullptr : &(*link);
}

void QFE::APPLICATION::ProjectGenerator::RemoveNode(std::uint64_t nodeId)
{
	if (selectedNodeId_ == nodeId) {
		selectedNodeId_ = 0;
		nodeSettingsOpen_ = false;
	}
	nodes_.erase(
		std::remove_if(
			nodes_.begin(), nodes_.end(),
			[nodeId](const ProjectNode& node) { return node.id == nodeId; }),
		nodes_.end());
	links_.erase(
		std::remove_if(
			links_.begin(), links_.end(),
			[nodeId](const ProjectLink& link) {
				return link.sourceNodeId == nodeId || link.targetNodeId == nodeId;
			}),
		links_.end());
	if (selectedLinkId_ != 0 && FindLink(selectedLinkId_) == nullptr) {
		selectedLinkId_ = 0;
		linkSettingsOpen_ = false;
	}
	for (ProjectGroup& group : groups_) {
		group.nodeIds.erase(
			std::remove(group.nodeIds.begin(), group.nodeIds.end(), nodeId),
			group.nodeIds.end());
	}
	groups_.erase(
		std::remove_if(
			groups_.begin(), groups_.end(),
			[this](const ProjectGroup& group) {
				if (!group.nodeIds.empty()) {
					return false;
				}
				if (selectedGroupId_ == group.id) {
					selectedGroupId_ = 0;
					groupSettingsOpen_ = false;
				}
				return true;
			}),
		groups_.end());
}

ProjectGroup* QFE::APPLICATION::ProjectGenerator::FindGroup(
	std::uint64_t groupId)
{
	const auto group = std::find_if(
		groups_.begin(), groups_.end(),
		[groupId](const ProjectGroup& value) { return value.id == groupId; });
	return group == groups_.end() ? nullptr : &(*group);
}

const ProjectGroup* QFE::APPLICATION::ProjectGenerator::FindGroupForNode(
	std::uint64_t nodeId) const
{
	const auto group = std::find_if(groups_.begin(), groups_.end(),
		[nodeId](const ProjectGroup& value) {
			return std::find(value.nodeIds.begin(), value.nodeIds.end(), nodeId) !=
				value.nodeIds.end();
		});
	return group == groups_.end() ? nullptr : &(*group);
}

void QFE::APPLICATION::ProjectGenerator::SynchronizeGroupMembership()
{
	if (!nodeEditorFramework_.IsInitialized() || groups_.empty() ||
		std::any_of(nodes_.begin(), nodes_.end(),
			[](const ProjectNode& node) { return !node.positionInitialized; }) ||
		std::any_of(groups_.begin(), groups_.end(),
			[](const ProjectGroup& group) { return !group.positionInitialized; })) {
		return;
	}

	struct GroupBounds {
		ImVec2 minimum;
		ImVec2 maximum;
		ImVec2 position;
	};
	std::vector<GroupBounds> bounds;
	bounds.reserve(groups_.size());
	for (const ProjectGroup& group : groups_) {
		ImVec2 minimum, maximum;
		if (!GetGroupContentBounds(nodeEditorFramework_, group,
			minimum, maximum)) {
			return;
		}
		bounds.push_back({ minimum, maximum,
			nodeEditorFramework_.GetNodePosition(ToEditorGroupId(group.id)) });
	}

	std::vector<std::vector<std::uint64_t>> memberships(groups_.size());
	std::vector<ImVec2> nodePositions;
	nodePositions.reserve(nodes_.size());
	for (const ProjectNode& node : nodes_) {
		const ImVec2 position =
			nodeEditorFramework_.GetNodePosition(ToEditorNodeId(node.id));
		const ImVec2 size =
			nodeEditorFramework_.GetNodeSize(ToEditorNodeId(node.id));
		if (position.x == FLT_MAX || position.y == FLT_MAX ||
			size.x <= 0.0f || size.y <= 0.0f) {
			return;
		}
		nodePositions.push_back(position);
		const ProjectGroup* previousGroup = FindGroupForNode(node.id);
		std::size_t chosenIndex = groups_.size();
		float chosenArea = FLT_MAX;
		for (std::size_t index = 0; index < groups_.size(); ++index) {
			const GroupBounds& group = bounds[index];
			if (position.x < group.minimum.x - 1.0f ||
				position.y < group.minimum.y - 1.0f ||
				position.x + size.x > group.maximum.x + 1.0f ||
				position.y + size.y > group.maximum.y + 1.0f) {
				continue;
			}
			const float area = (group.maximum.x - group.minimum.x) *
				(group.maximum.y - group.minimum.y);
			if (area < chosenArea ||
				(area == chosenArea && previousGroup == &groups_[index])) {
				chosenIndex = index;
				chosenArea = area;
			}
		}
		if (chosenIndex != groups_.size()) {
			memberships[chosenIndex].push_back(node.id);
		}
	}
	for (std::size_t index = 0; index < groups_.size(); ++index) {
		groups_[index].nodeIds = std::move(memberships[index]);
		groups_[index].initialPosition = bounds[index].position;
		groups_[index].size = ImVec2(
			bounds[index].maximum.x - bounds[index].minimum.x,
			bounds[index].maximum.y - bounds[index].minimum.y);
	}
	for (std::size_t index = 0; index < nodes_.size(); ++index) {
		nodes_[index].initialPosition = nodePositions[index];
	}
}

void QFE::APPLICATION::ProjectGenerator::RemoveGroup(std::uint64_t groupId)
{
	groups_.erase(
		std::remove_if(
			groups_.begin(), groups_.end(),
			[groupId](const ProjectGroup& group) { return group.id == groupId; }),
		groups_.end());
	if (selectedGroupId_ == groupId) {
		selectedGroupId_ = 0;
		groupSettingsOpen_ = false;
	}
}

void QFE::APPLICATION::ProjectGenerator::UpdateGroupBounds(ProjectGroup& group)
{
	if (group.nodeIds.empty()) {
		return;
	}

	ImVec2 minimum(FLT_MAX, FLT_MAX);
	ImVec2 maximum(-FLT_MAX, -FLT_MAX);
	const bool editorIsCurrent = nodeEditorFramework_.IsInitialized();
	for (const std::uint64_t nodeId : group.nodeIds) {
		const ProjectNode* node = FindNode(nodeId);
		if (node == nullptr) {
			continue;
		}

		ImVec2 position = node->initialPosition;
		ImVec2 nodeSize(180.0f, 100.0f);
		if (editorIsCurrent) {
			const ImVec2 editorPosition =
				nodeEditorFramework_.GetNodePosition(ToEditorNodeId(nodeId));
			const ImVec2 editorSize =
				nodeEditorFramework_.GetNodeSize(ToEditorNodeId(nodeId));
			if (editorPosition.x != FLT_MAX && editorPosition.y != FLT_MAX) {
				position = editorPosition;
			}
			if (editorSize.x > 0.0f && editorSize.y > 0.0f) {
				nodeSize = editorSize;
			}
		}

		minimum.x = std::min(minimum.x, position.x);
		minimum.y = std::min(minimum.y, position.y);
		maximum.x = std::max(maximum.x, position.x + nodeSize.x);
		maximum.y = std::max(maximum.y, position.y + nodeSize.y);
	}

	if (minimum.x == FLT_MAX || minimum.y == FLT_MAX) {
		return;
	}

	const ImVec2 padding(48.0f, 48.0f);
	group.initialPosition = ImVec2(
		minimum.x - padding.x, minimum.y - padding.y);
	group.size = ImVec2(
		maximum.x - minimum.x + padding.x * 2.0f,
		maximum.y - minimum.y + padding.y * 2.0f);
	group.size.x = std::max(group.size.x, 240.0f);
	group.size.y = std::max(group.size.y, 160.0f);
	group.positionInitialized = false;
}

void QFE::APPLICATION::ProjectGenerator::DrawProjectGroup(
	QFE::FRAMEWORK::NodeEditorFramework& editor, ProjectGroup& group)
{
	const ImVec2 labelPosition = ImGui::GetCursorScreenPos();
	ImGui::GetWindowDrawList()->AddText(
		labelPosition, IM_COL32(235, 235, 235, 255),
		group.name.empty() ? "Group" : group.name.c_str());
	editor.Group(group.size);
}

void QFE::APPLICATION::ProjectGenerator::GroupSelectedNodes(
	const std::vector<std::uint64_t>& selectedNodeIds)
{
	std::vector<std::uint64_t> validNodeIds;
	for (const std::uint64_t nodeId : selectedNodeIds) {
		if (FindNode(nodeId) != nullptr &&
			std::find(validNodeIds.begin(), validNodeIds.end(), nodeId) ==
			validNodeIds.end()) {
			validNodeIds.push_back(nodeId);
		}
	}
	if (validNodeIds.size() < 2) {
		return;
	}

	ProjectGroup group;
	group.id = nextGroupId_++;
	group.name = "Group_" + std::to_string(group.id);
	group.nodeIds = validNodeIds;
	UpdateGroupBounds(group);
	group.needsBoundsUpdate = false;

	for (ProjectGroup& existingGroup : groups_) {
		existingGroup.nodeIds.erase(
			std::remove_if(
				existingGroup.nodeIds.begin(), existingGroup.nodeIds.end(),
				[&validNodeIds](std::uint64_t nodeId) {
					return std::find(validNodeIds.begin(), validNodeIds.end(), nodeId) !=
						validNodeIds.end();
				}),
			existingGroup.nodeIds.end());
	}
	groups_.erase(
		std::remove_if(
			groups_.begin(), groups_.end(),
			[](const ProjectGroup& existingGroup) {
				return existingGroup.nodeIds.empty();
			}),
		groups_.end());

	groups_.push_back(std::move(group));
	selectedGroupId_ = groups_.back().id;
	groupSettingsOpen_ = true;
	selectedNodeId_ = 0;
	nodeSettingsOpen_ = false;

	if (nodeEditorFramework_.IsInitialized()) {
		const ProjectGroup& createdGroup = groups_.back();
		const QFE::FRAMEWORK::NodeEditorFramework::NodeId editorGroupId =
			ToEditorGroupId(createdGroup.id);
		nodeEditorFramework_.SetNodePosition(
			editorGroupId, createdGroup.initialPosition);
		nodeEditorFramework_.SetGroupSize(editorGroupId, createdGroup.size);
		nodeEditorFramework_.ClearSelection();
		nodeEditorFramework_.SelectNode(editorGroupId);
	}
	premakeStatus_ = "Grouped " + std::to_string(validNodeIds.size()) +
		" node(s). Set the Premake group name in Group Settings.";
}

void QFE::APPLICATION::ProjectGenerator::DeleteSelectedNodes(
	const std::vector<std::uint64_t>& selectedNodeIds)
{
	std::vector<std::uint64_t> validNodeIds;
	for (const std::uint64_t nodeId : selectedNodeIds) {
		if (FindNode(nodeId) != nullptr &&
			std::find(validNodeIds.begin(), validNodeIds.end(), nodeId) ==
			validNodeIds.end()) {
			validNodeIds.push_back(nodeId);
		}
	}
	for (const std::uint64_t nodeId : validNodeIds) {
		RemoveNode(nodeId);
	}
	if (nodeEditorFramework_.IsInitialized()) {
		nodeEditorFramework_.ClearSelection();
	}
	selectedNodeId_ = 0;
	selectedGroupId_ = 0;
	nodeSettingsOpen_ = false;
	groupSettingsOpen_ = false;
	premakeStatus_ = "Deleted " + std::to_string(validNodeIds.size()) +
		" selected node(s).";
}

void QFE::APPLICATION::ProjectGenerator::DrawNodeContextMenu(
	const std::vector<std::uint64_t>& selectedNodeIds,
	const std::vector<std::uint64_t>& selectedLinkIds,
	const std::vector<std::uint64_t>& selectedGroupIds)
{
	if (selectedNodeIds.empty() && selectedLinkIds.empty() &&
		selectedGroupIds.empty()) {
		return;
	}
	if (!ImGui::BeginPopupContextWindow(
		"NodeEditorContextMenu", ImGuiPopupFlags_MouseButtonRight)) {
		return;
	}

	if (!selectedNodeIds.empty()) {
		ImGui::Text("Selected nodes: %d",
			static_cast<int>(selectedNodeIds.size()));
		ImGui::Separator();
		if (ImGui::MenuItem(
			"Group Selected Nodes", nullptr, false, selectedNodeIds.size() >= 2)) {
			GroupSelectedNodes(selectedNodeIds);
		}
		if (ImGui::MenuItem("Delete Selected Nodes")) {
			DeleteSelectedNodes(selectedNodeIds);
		}
	}
	if (!selectedLinkIds.empty()) {
		if (!selectedNodeIds.empty()) {
			ImGui::Separator();
		}
		ImGui::Text("Selected links: %d",
			static_cast<int>(selectedLinkIds.size()));
		ImGui::Separator();
		if (ImGui::MenuItem("Link Settings...")) {
			selectedLinkId_ = selectedLinkIds.front();
			linkSettingsOpen_ = true;
		}
		if (ImGui::MenuItem("Delete Selected Links")) {
			DeleteSelectedLinks(selectedLinkIds);
		}
	}
	if (!selectedGroupIds.empty()) {
		if (!selectedNodeIds.empty() || !selectedLinkIds.empty()) {
			ImGui::Separator();
		}
		ImGui::Text("Selected groups: %d",
			static_cast<int>(selectedGroupIds.size()));
		ImGui::Separator();
		if (ImGui::MenuItem("Create Directory and Add Project...", nullptr,
			false, selectedGroupIds.size() == 1)) {
			createProjectGroupId_ = selectedGroupIds.front();
			newProjectRelativeDirectory_.clear();
			newProjectName_.clear();
			createProjectError_.clear();
			openCreateProjectPopupRequested_ = true;
		}
	}
	ImGui::EndPopup();
}

void QFE::APPLICATION::ProjectGenerator::DrawCreateProjectInGroupPopup()
{
	constexpr const char* popupName = "Create Directory and Add Project";
	if (openCreateProjectPopupRequested_) {
		ImGui::OpenPopup(popupName);
		openCreateProjectPopupRequested_ = false;
	}

	ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal(
		popupName, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		return;
	}

	const ProjectGroup* group = FindGroup(createProjectGroupId_);
	if (group == nullptr) {
		ImGui::TextUnformatted("The selected group no longer exists.");
		if (ImGui::Button("Close")) {
			ImGui::CloseCurrentPopup();
			createProjectGroupId_ = 0;
		}
		ImGui::EndPopup();
		return;
	}

	ImGui::Text("Group: %s", group->name.empty() ? "Group" : group->name.c_str());
	ImGui::TextWrapped(
		"Create a directory below the project root, add it as a project node, "
		"and place that node in the selected group.");
	ImGui::Separator();
	ImGui::TextUnformatted("Relative directory");
	ImGui::SetNextItemWidth(-FLT_MIN);
	const bool submitted = ImGui::InputTextWithHint(
		"##NewProjectRelativeDirectory", "example: engine/network",
		&newProjectRelativeDirectory_, ImGuiInputTextFlags_EnterReturnsTrue);
	ImGui::TextUnformatted("Premake project name");
	ImGui::SetNextItemWidth(-FLT_MIN);
	ImGui::InputTextWithHint(
		"##NewProjectName", "empty: use the directory name", &newProjectName_);
	if (!directoryManager_.GetLootDirectory().empty()) {
		ImGui::TextDisabled("Root: %s",
			directoryManager_.GetLootDirectory().c_str());
	}
	if (!createProjectError_.empty()) {
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.35f, 0.35f, 1.0f));
		ImGui::TextWrapped("%s", createProjectError_.c_str());
		ImGui::PopStyleColor();
	}

	const bool canCreate = !Trim(newProjectRelativeDirectory_).empty();
	if (ImGui::Button("Create", ImVec2(100.0f, 0.0f)) || submitted) {
		if (!canCreate) {
			createProjectError_ = "Enter a relative directory.";
		} else if (CreateDirectoryProjectInGroup(
			createProjectGroupId_, newProjectRelativeDirectory_, newProjectName_)) {
			ImGui::CloseCurrentPopup();
			createProjectGroupId_ = 0;
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f))) {
		ImGui::CloseCurrentPopup();
		createProjectGroupId_ = 0;
		createProjectError_.clear();
	}
	ImGui::EndPopup();
}

bool QFE::APPLICATION::ProjectGenerator::CreateDirectoryProjectInGroup(
	std::uint64_t groupId, const std::string& relativeDirectory,
	const std::string& projectName)
{
	ProjectGroup* group = FindGroup(groupId);
	if (group == nullptr) {
		createProjectError_ = "The selected group no longer exists.";
		return false;
	}
	if (directoryManager_.GetLootDirectory().empty()) {
		createProjectError_ = "Select a project root directory first.";
		return false;
	}

	const std::string trimmedDirectory = Trim(relativeDirectory);
	const std::filesystem::path requestedPath(
		QFE::ConvertString(trimmedDirectory));
	if (requestedPath.empty() || requestedPath.has_root_name() ||
		requestedPath.has_root_directory()) {
		createProjectError_ =
			"Enter a relative directory below the project root.";
		return false;
	}
	const std::filesystem::path normalizedRelativePath =
		requestedPath.lexically_normal();
	if (normalizedRelativePath.empty() || normalizedRelativePath == L".") {
		createProjectError_ = "Enter a directory below the project root.";
		return false;
	}
	for (const std::filesystem::path& component : normalizedRelativePath) {
		if (component == L"..") {
			createProjectError_ =
				"The directory must stay below the project root.";
			return false;
		}
	}

	const std::filesystem::path rootPath = NormalizePath(
		QFE::ConvertString(directoryManager_.GetLootDirectory()));
	const std::filesystem::path directoryPath = NormalizePath(
		rootPath / normalizedRelativePath);
	const std::filesystem::path pathBelowRoot =
		directoryPath.lexically_relative(rootPath);
	if (pathBelowRoot.empty() || pathBelowRoot == L".") {
		createProjectError_ = "Enter a directory below the project root.";
		return false;
	}
	for (const std::filesystem::path& component : pathBelowRoot) {
		if (component == L"..") {
			createProjectError_ =
				"The directory must stay below the project root.";
			return false;
		}
	}
	if (HasNodeForDirectory(directoryPath)) {
		createProjectError_ =
			"A project node already exists for this directory.";
		return false;
	}

	const std::string directoryName =
		QFE::ConvertString(directoryPath.filename().wstring());
	const std::string resolvedProjectName = Trim(projectName).empty()
		? directoryName
		: Trim(projectName);
	if (directoryName.empty() || resolvedProjectName.empty()) {
		createProjectError_ = "The directory and project name cannot be empty.";
		return false;
	}
	const auto namesEqual = [](std::string_view left, std::string_view right) {
		return left.size() == right.size() && std::equal(
			left.begin(), left.end(), right.begin(),
			[](char leftCharacter, char rightCharacter) {
				return std::tolower(static_cast<unsigned char>(leftCharacter)) ==
					std::tolower(static_cast<unsigned char>(rightCharacter));
			});
	};
	if (std::any_of(nodes_.begin(), nodes_.end(),
		[&resolvedProjectName, &namesEqual](const ProjectNode& node) {
			const std::string existingName = Trim(node.projectName).empty()
				? node.name
				: Trim(node.projectName);
			return namesEqual(existingName, resolvedProjectName);
		})) {
		createProjectError_ =
			"A project with this Premake project name already exists.";
		return false;
	}

	ImVec2 groupMinimum, groupMaximum;
	if (!nodeEditorFramework_.IsInitialized() ||
		!GetGroupContentBounds(nodeEditorFramework_, *group,
			groupMinimum, groupMaximum)) {
		createProjectError_ = "The group is not available in the node editor.";
		return false;
	}
	const ImVec4 editorPadding = nodeEditorFramework_.GetNodePadding();
	const float contentWidth = std::max(150.0f,
		std::max(ImGui::CalcTextSize(directoryName.c_str()).x,
			std::max(ImGui::CalcTextSize(resolvedProjectName.c_str()).x,
				ImGui::CalcTextSize("in").x + ImGui::CalcTextSize("out").x + 64.0f)));
	const bool hasSecondLabel = resolvedProjectName != directoryName;
	const ImVec2 nodeSize(
		contentWidth + editorPadding.x + editorPadding.z + 8.0f,
		ImGui::GetTextLineHeight() * (hasSecondLabel ? 3.0f : 2.0f) +
		ImGui::GetFrameHeight() +
		ImGui::GetStyle().ItemSpacing.y * (hasSecondLabel ? 3.0f : 2.0f) +
		editorPadding.y + editorPadding.w + 8.0f);
	constexpr float margin = 8.0f;
	if (groupMaximum.x - groupMinimum.x < nodeSize.x + margin * 2.0f ||
		groupMaximum.y - groupMinimum.y < nodeSize.y + margin * 2.0f) {
		createProjectError_ = "Resize the group to fit the new node.";
		return false;
	}
	ImVec2 newNodePosition(groupMinimum.x + margin, groupMinimum.y + margin);
	bool foundFreeSpace = false;
	for (float y = newNodePosition.y;
		y + nodeSize.y <= groupMaximum.y - margin && !foundFreeSpace;
		y += 24.0f) {
		for (float x = newNodePosition.x;
			x + nodeSize.x <= groupMaximum.x - margin;
			x += 24.0f) {
			bool overlaps = false;
			for (const std::uint64_t memberNodeId : group->nodeIds) {
				const ImVec2 memberPosition = nodeEditorFramework_.GetNodePosition(
					ToEditorNodeId(memberNodeId));
				const ImVec2 memberSize = nodeEditorFramework_.GetNodeSize(
					ToEditorNodeId(memberNodeId));
				if (memberPosition.x != FLT_MAX && memberPosition.y != FLT_MAX &&
					memberSize.x > 0.0f && memberSize.y > 0.0f &&
					x < memberPosition.x + memberSize.x + margin &&
					x + nodeSize.x + margin > memberPosition.x &&
					y < memberPosition.y + memberSize.y + margin &&
					y + nodeSize.y + margin > memberPosition.y) {
					overlaps = true;
					break;
				}
			}
			if (!overlaps) {
				newNodePosition = ImVec2(x, y);
				foundFreeSpace = true;
				break;
			}
		}
	}

	std::error_code createError;
	std::filesystem::create_directories(directoryPath, createError);
	if (createError || !std::filesystem::is_directory(directoryPath, createError)) {
		createProjectError_ = "Could not create the project directory.";
		if (createError) {
			createProjectError_ += " " + createError.message();
		}
		return false;
	}

	ProjectNode node;
	node.id = nextNodeId_++;
	node.name = directoryName;
	node.projectName = resolvedProjectName;
	node.directoryPath = directoryPath;
	node.initialPosition = newNodePosition;
	const std::uint64_t createdNodeId = node.id;
	nodes_.emplace_back(std::move(node));
	group->nodeIds.push_back(createdNodeId);
	EnsureConfigurationData();

	// Refresh the directory tree. If a previous asynchronous scan is still
	// running, Update() starts the refresh as soon as that scan has completed.
	const std::string rootDirectory = directoryManager_.GetLootDirectory();
	directoryRefreshPending_ =
		!directoryManager_.SetLootDirectory(rootDirectory);
	createProjectError_.clear();
	premakeStatus_ = "Created directory and added project '" +
		resolvedProjectName + "' to group '" +
		(group->name.empty() ? std::string("Group") : group->name) +
		(foundFreeSpace ? "'." : "'. Move the overlapping node as needed.");
	return true;
}

void QFE::APPLICATION::ProjectGenerator::DeleteSelectedLinks(
	const std::vector<std::uint64_t>& selectedLinkIds)
{
	std::unordered_set<std::uint64_t> linkIds(
		selectedLinkIds.begin(), selectedLinkIds.end());
	const std::size_t previousLinkCount = links_.size();
	links_.erase(
		std::remove_if(
			links_.begin(), links_.end(),
			[&linkIds](const ProjectLink& link) {
				return linkIds.contains(link.id);
			}),
		links_.end());
	const std::size_t deletedLinkCount = previousLinkCount - links_.size();

	if (nodeEditorFramework_.IsInitialized()) {
		nodeEditorFramework_.ClearSelection();
	}
	if (selectedLinkId_ != 0 && FindLink(selectedLinkId_) == nullptr) {
		selectedLinkId_ = 0;
		linkSettingsOpen_ = false;
	}
	premakeStatus_ = "Deleted " + std::to_string(deletedLinkCount) +
		" selected link(s).";
}

void QFE::APPLICATION::ProjectGenerator::LinkSettingsWindow()
{
	if (!linkSettingsOpen_ || selectedLinkId_ == 0) {
		return;
	}

	ProjectLink* link = FindLink(selectedLinkId_);
	if (link == nullptr) {
		selectedLinkId_ = 0;
		linkSettingsOpen_ = false;
		return;
	}

	const ProjectNode* sourceNode = FindNode(link->sourceNodeId);
	const ProjectNode* targetNode = FindNode(link->targetNodeId);
	if (sourceNode == nullptr || targetNode == nullptr) {
		selectedLinkId_ = 0;
		linkSettingsOpen_ = false;
		return;
	}

	const std::string sourceLabel = sourceNode->projectName.empty()
		? sourceNode->name : sourceNode->projectName;
	const std::string targetLabel = targetNode->projectName.empty()
		? targetNode->name : targetNode->projectName;

	ImGui::SetNextWindowSize(ImVec2(420.0f, 260.0f), ImGuiCond_FirstUseEver);
	bool isOpen = linkSettingsOpen_;
	bool deleteRequested = false;
	if (ImGui::Begin("Link Settings", &isOpen)) {
		ImGui::TextUnformatted("Project relationship");
		ImGui::Text("Source: %s", sourceLabel.c_str());
		ImGui::Text("Target: %s", targetLabel.c_str());
		ImGui::TextWrapped(
			"The target project is the downstream project. Choose whether it "
			"should depend on the source project.");
		ImGui::Separator();

		ImGui::TextUnformatted("Dependency scope");
		ProjectLinkDependencyMode requestedMode = link->dependencyMode;
		if (ImGui::RadioButton("Include lower dependencies (red)",
			requestedMode == ProjectLinkDependencyMode::Transitive)) {
			requestedMode = ProjectLinkDependencyMode::Transitive;
		}
		if (ImGui::RadioButton("Direct project only (green)",
			requestedMode == ProjectLinkDependencyMode::DirectOnly)) {
			requestedMode = ProjectLinkDependencyMode::DirectOnly;
		}
		if (requestedMode != link->dependencyMode) {
			link->dependencyMode = requestedMode;
			premakeStatus_ = requestedMode ==
				ProjectLinkDependencyMode::Transitive
				? "Link includes lower project dependencies."
				: "Link depends on the direct project only.";
		}
		ImGui::TextColored(GetLinkColor(link->dependencyMode),
			link->dependencyMode == ProjectLinkDependencyMode::Transitive
				? "Target depends on this project and its lower dependencies."
				: "Target depends on this project only.");

		if (ImGui::Button("Delete Link")) {
			deleteRequested = true;
		}
	}
	ImGui::End();

	if (deleteRequested) {
		DeleteSelectedLinks({ selectedLinkId_ });
	} else if (!isOpen) {
		selectedLinkId_ = 0;
		linkSettingsOpen_ = false;
		if (nodeEditorFramework_.IsInitialized()) {
			nodeEditorFramework_.ClearSelection();
		}
	}
}

void QFE::APPLICATION::ProjectGenerator::GroupSettingsWindow()
{
	if (!groupSettingsOpen_ || selectedGroupId_ == 0) {
		return;
	}

	ProjectGroup* group = FindGroup(selectedGroupId_);
	if (group == nullptr) {
		selectedGroupId_ = 0;
		groupSettingsOpen_ = false;
		return;
	}

	ImGui::SetNextWindowSize(ImVec2(360.0f, 220.0f), ImGuiCond_FirstUseEver);
	bool isOpen = groupSettingsOpen_;
	bool shouldRemove = false;
	if (ImGui::Begin("Group Settings", &isOpen)) {
		ImGui::Text("Premake group");
		ImGui::InputText("Name", &group->name);
		ImGui::Text("Members: %d", static_cast<int>(group->nodeIds.size()));
		ImGui::TextWrapped(
			"The name is emitted as Premake: group \"name\".");
		if (ImGui::Button("Ungroup")) {
			shouldRemove = true;
		}
	}
	ImGui::End();

	if (shouldRemove) {
		RemoveGroup(group->id);
	} else if (!isOpen) {
		selectedGroupId_ = 0;
		groupSettingsOpen_ = false;
	}
}

void QFE::APPLICATION::ProjectGenerator::CommonPremakeSettingsWindow()
{
	if (!commonPremakeSettingsOpen_) {
		return;
	}
	EnsureConfigurationData();

	ImGui::SetNextWindowSize(ImVec2(620.0f, 760.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(
		ImVec2(440.0f, 460.0f), ImVec2(FLT_MAX, FLT_MAX));
	bool isOpen = commonPremakeSettingsOpen_;
	if (ImGui::Begin("Common Premake Settings", &isOpen)) {
		ImGui::TextWrapped(
			"Workspace settings are written to the root premake5.lua. "
			"Editing the All Configurations tab applies the value to every configuration.");
		ImGui::Separator();

		ImGui::TextUnformatted("Workspace name");
		ImGui::InputText("##CommonWorkspaceName",
			&commonPremakeSettings_.workspaceName);

		const std::vector<std::string> configurations =
			SplitLines(commonPremakeSettings_.configurations);
		auto drawSettings = [&](const char* id,
			const std::vector<PremakeConfigurationSettings*>& targets) {
			if (targets.empty()) {
				return;
			}
			ImGui::PushID(id);
			auto drawText = [&](const char* label, const char* widgetId,
				std::string PremakeConfigurationSettings::* member,
				bool multiline = false, float height = 64.0f) {
				bool mixed = false;
				for (std::size_t index = 1; index < targets.size(); ++index) {
					if (targets[index]->*member != targets.front()->*member) {
						mixed = true;
						break;
					}
				}
				std::string value = mixed ? std::string{} : targets.front()->*member;
				ImGui::TextUnformatted(label);
				bool changed = false;
				if (multiline) {
					if (mixed) {
						ImGui::TextDisabled("<Mixed values>");
					}
					changed = ImGui::InputTextMultiline(widgetId, &value,
						ImVec2(-FLT_MIN, height), ImGuiInputTextFlags_AllowTabInput);
				} else {
					changed = ImGui::InputTextWithHint(widgetId,
						mixed ? "<Mixed values>" : "", &value);
				}
				if (changed) {
					for (PremakeConfigurationSettings* target : targets) {
						target->*member = value;
					}
				}
			};

			drawText("Architecture", "##Architecture",
				&PremakeConfigurationSettings::architecture);
			drawText("C++ dialect", "##CppDialect",
				&PremakeConfigurationSettings::cppDialect);
			ImGui::TextWrapped(
				"Visual Studio Utility projects use this setting for header IntelliSense too.");

			bool staticRuntimeMixed = false;
			for (std::size_t index = 1; index < targets.size(); ++index) {
				staticRuntimeMixed |= targets[index]->staticRuntime !=
					targets.front()->staticRuntime;
			}
			const char* staticRuntimePreview = staticRuntimeMixed
				? "<Mixed values>"
				: (targets.front()->staticRuntime ? "On" : "Off");
			ImGui::TextUnformatted("Static runtime");
			if (ImGui::BeginCombo("##StaticRuntime", staticRuntimePreview)) {
				for (const bool value : { true, false }) {
					if (ImGui::Selectable(value ? "On" : "Off")) {
						for (PremakeConfigurationSettings* target : targets) {
							target->staticRuntime = value;
						}
					}
				}
				ImGui::EndCombo();
			}

			drawText("Runtime", "##Runtime",
				&PremakeConfigurationSettings::runtime);
			drawText("Optimize", "##Optimize",
				&PremakeConfigurationSettings::optimize);
			drawText("Symbols", "##Symbols",
				&PremakeConfigurationSettings::symbols);
			drawText("Debug working directory", "##DebugDirectory",
				&PremakeConfigurationSettings::debugDirectory);
			ImGui::TextWrapped(
				"Premake tokens such as %%{cfg.buildcfg} and %%{cfg.platform} are supported.");
			drawText("Flags (one per line)", "##Flags",
				&PremakeConfigurationSettings::flags, true);
			drawText("Build options (one per line)", "##BuildOptions",
				&PremakeConfigurationSettings::buildOptions, true);
			drawText("Common include paths (one per line)", "##IncludePaths",
				&PremakeConfigurationSettings::includePaths, true, 88.0f);
			drawText("Global defines (one definition per line)", "##Defines",
				&PremakeConfigurationSettings::defines, true, 88.0f);
			ImGui::PopID();
		};

		if (ImGui::BeginTabBar("CommonConfigurationTabs")) {
			if (ImGui::BeginTabItem("All Configurations")) {
				std::vector<PremakeConfigurationSettings*> targets;
				for (const std::string& configuration : configurations) {
					targets.push_back(
						&commonPremakeSettings_.configurationSettings.at(configuration));
				}
				drawSettings("AllConfigurations", targets);
				ImGui::EndTabItem();
			}
			for (const std::string& configuration : configurations) {
				if (ImGui::BeginTabItem(configuration.c_str())) {
					drawSettings(configuration.c_str(), {
						&commonPremakeSettings_.configurationSettings.at(configuration) });
					ImGui::EndTabItem();
				}
			}
			ImGui::EndTabBar();
		}

		ImGui::Separator();
		if (ImGui::Button("Generate Premake Hierarchy")) {
			GenerateCentralPremake();
		}
		ImGui::SameLine();
		if (ImGui::Button("Reset Defaults")) {
			commonPremakeSettings_ = PremakeCommonSettings{};
		}
		ImGui::SameLine();
		if (ImGui::Button("Close")) {
			isOpen = false;
		}
	}
	ImGui::End();

	commonPremakeSettingsOpen_ = isOpen;
}

void QFE::APPLICATION::ProjectGenerator::NodeEditorWindow()
{
	// Keep the first-use size, but do not force a minimum size.  A dock node can
	// legitimately be smaller than the minimum constraint and ImGui's window
	// clip rect may then remain larger than the actual docked window.
	ImGui::SetNextWindowSize(ImVec2(960.0f, 640.0f), ImGuiCond_FirstUseEver);
	const ImGuiWindowFlags windowFlags =
		ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
	if (!ImGui::Begin("Node Editor", nullptr, windowFlags)) {
		ImGui::End();
		return;
	}
	if (!nodeEditorFramework_.IsInitialized()) {
		ImGui::TextUnformatted("Node editor is not initialized.");
		ImGui::End();
		return;
	}

	// Node Editor 0.9.3 has a ClipRect edge case when its canvas is the only
	// active widget in a window.  Keep a regular ImGui item before the canvas;
	// this also gives the editor a stable content origin after docking/resizing.
	ImGui::TextDisabled("Project Dependency Graph");
	ImGui::Separator();
	ImGui::TextColored(GetLinkColor(ProjectLinkDependencyMode::Transitive),
		"Red: includes lower project dependencies");
	ImGui::SameLine();
	ImGui::TextColored(GetLinkColor(ProjectLinkDependencyMode::DirectOnly),
		"Green: direct project only");
	ImGui::SameLine();
	ImGui::TextColored(GetExternalNodeTextColor(),
		"Purple: external library (warnings disabled)");
	const ImVec2 canvasSize = ImGui::GetContentRegionAvail();
	if (canvasSize.x <= 0.0f || canvasSize.y <= 0.0f) {
		ImGui::End();
		return;
	}
	const ImVec2 canvasScreenTopLeft = ImGui::GetCursorScreenPos();
	nodeEditorVisibleCenter_ = nodeEditorFramework_.ScreenToCanvas(ImVec2(
		canvasScreenTopLeft.x + canvasSize.x * 0.5f,
		canvasScreenTopLeft.y + canvasSize.y * 0.5f));
	nodeEditorVisibleCenterInitialized_ = true;

	using FrameworkNode = QFE::FRAMEWORK::NodeEditorFramework::Node;
	using FrameworkLink = QFE::FRAMEWORK::NodeEditorFramework::Link;
	std::vector<FrameworkNode> editorNodes;
	editorNodes.reserve(groups_.size() + nodes_.size());
	for (ProjectGroup& group : groups_) {
		FrameworkNode editorNode;
		editorNode.id = ToEditorGroupId(group.id);
		editorNode.position = group.initialPosition;
		editorNode.positionInitialized = group.positionInitialized;
		editorNode.isGroup = true;
		editorNode.groupSize = group.size;
		ProjectGroup* groupPointer = &group;
		editorNode.draw = [this, groupPointer](
			QFE::FRAMEWORK::NodeEditorFramework& editor) {
			DrawProjectGroup(editor, *groupPointer);
		};
		editorNodes.push_back(std::move(editorNode));
	}
	for (ProjectNode& node : nodes_) {
		FrameworkNode editorNode;
		editorNode.id = ToEditorNodeId(node.id);
		editorNode.position = node.initialPosition;
		editorNode.positionInitialized = node.positionInitialized;
		ProjectNode* nodePointer = &node;
		editorNode.draw = [this, nodePointer](
			QFE::FRAMEWORK::NodeEditorFramework& editor) {
			DrawProjectNode(editor, *nodePointer);
		};
		editorNodes.push_back(std::move(editorNode));
	}

	std::vector<FrameworkLink> editorLinks;
	editorLinks.reserve(links_.size());
	for (const ProjectLink& link : links_) {
		// The framework keeps the input pin first, matching Node Editor's
		// QueryNewLink() order and the dependency direction used by the model.
		editorLinks.push_back({
			ToEditorLinkId(link.id),
			ToInputPinId(link.targetNodeId),
			ToOutputPinId(link.sourceNodeId),
			GetLinkColor(link.dependencyMode),
			GetLinkThickness(),
		});
	}

	nodeEditorFramework_.Draw("Project Dependency Graph", canvasSize,
		editorNodes, editorLinks);

	for (const FrameworkNode& editorNode : editorNodes) {
		const std::uint64_t nodeId = DecodeNodeEditorNodeId(editorNode.id);
		if (nodeId != 0) {
			if (ProjectNode* node = FindNode(nodeId); node != nullptr) {
				node->initialPosition = editorNode.position;
				node->positionInitialized = editorNode.positionInitialized;
			}
			continue;
		}
		const std::uint64_t groupId = DecodeNodeEditorGroupId(editorNode.id);
		if (groupId != 0) {
			if (ProjectGroup* group = FindGroup(groupId); group != nullptr) {
				group->initialPosition = editorNode.position;
				group->positionInitialized = editorNode.positionInitialized;
			}
		}
	}

	for (ProjectGroup& group : groups_) {
		if (!group.needsBoundsUpdate) {
			continue;
		}
		UpdateGroupBounds(group);
		group.needsBoundsUpdate = false;
	}
	SynchronizeGroupMembership();
	DrawNodeContextMenu(selectedNodeIdsForContextMenu_,
		selectedLinkIdsForContextMenu_, selectedGroupIdsForContextMenu_);
	DrawCreateProjectInGroupPopup();

	if (pendingNodeRemovalId_ != 0) {
		RemoveNode(pendingNodeRemovalId_);
		pendingNodeRemovalId_ = 0;
		selectedNodeIdsForContextMenu_.clear();
		selectedLinkIdsForContextMenu_.clear();
		selectedGroupIdsForContextMenu_.clear();
	}

	ImGui::End();
}

void QFE::APPLICATION::ProjectGenerator::DrawProjectNode(
	QFE::FRAMEWORK::NodeEditorFramework& editor, ProjectNode& node)
{
	const QFE::FRAMEWORK::NodeEditorFramework::PinId inputPinId =
		ToInputPinId(node.id);
	const QFE::FRAMEWORK::NodeEditorFramework::PinId outputPinId =
		ToOutputPinId(node.id);
	const std::string projectLabel = node.projectName.empty()
		? node.name
		: node.projectName;
	const std::string operatingSystemsLabel = node.isFrameworkLayer
		? GetSupportedOperatingSystemsLabel(node)
		: std::string{};
	const float inputPinWidth = ImGui::CalcTextSize("in").x;
	const float outputPinWidth = ImGui::CalcTextSize("out").x;
	const float contentWidth = std::max(
		150.0f,
		std::max(ImGui::CalcTextSize(node.name.c_str()).x,
			std::max(ImGui::CalcTextSize(projectLabel.c_str()).x,
				std::max(ImGui::CalcTextSize(operatingSystemsLabel.c_str()).x,
					inputPinWidth + outputPinWidth + 64.0f))));

	if (node.isFrameworkLayer) {
		editor.PushStyleColor(ax::NodeEditor::StyleColor_NodeBg,
			ImVec4(0.16f, 0.52f, 0.68f, 0.94f));
		editor.PushStyleColor(ax::NodeEditor::StyleColor_NodeBorder,
			ImVec4(0.55f, 0.88f, 1.0f, 0.95f));
  }
	if (node.externalLibrary) {
		editor.PushStyleColor(ed::StyleColor_NodeBg,
			GetExternalNodeBackgroundColor());
		editor.PushStyleColor(ed::StyleColor_NodeBorder,
			GetExternalNodeBorderColor());
	}
	ImGui::TextUnformatted(node.name.c_str());
	if (projectLabel != node.name) {
		ImGui::TextDisabled("%s", projectLabel.c_str());
	}
	if (node.isFrameworkLayer) {
		ImGui::TextUnformatted(operatingSystemsLabel.c_str());
  }
	if (node.externalLibrary) {
		ImGui::TextColored(GetExternalNodeTextColor(), "External library");
	}

	// PinPivotRect() and DrawList use screen coordinates. GetCursorPos() is
	// window-local and would drift under zooming or docking.
	const ImVec2 pinRowStart = ImGui::GetCursorScreenPos();
	const float pinCenterY = pinRowStart.y + ImGui::GetTextLineHeight() * 0.5f;
	const auto& nodeStyle = editor.GetStyle();
	const ImVec2 inputSocket(
		pinRowStart.x - nodeStyle.NodePadding.x, pinCenterY);
	const float outputStartX = pinRowStart.x + contentWidth - outputPinWidth;
	const ImVec2 outputSocket(
		pinRowStart.x + contentWidth + nodeStyle.NodePadding.z, pinCenterY);

	editor.BeginPin(inputPinId,
		QFE::FRAMEWORK::NodeEditorFramework::PinKind::Input);
	editor.PinPivotRect(inputSocket, inputSocket);
	ImGui::TextUnformatted("in");
	editor.EndPin();

	ImGui::SameLine(0.0f, 0.0f);
	const float spacerWidth = outputStartX - ImGui::GetCursorScreenPos().x;
	if (spacerWidth > 0.0f) {
		ImGui::Dummy(ImVec2(spacerWidth, 0.0f));
		ImGui::SameLine(0.0f, 0.0f);
	}

	editor.BeginPin(outputPinId,
		QFE::FRAMEWORK::NodeEditorFramework::PinKind::Output);
	editor.PinPivotRect(outputSocket, outputSocket);
	ImGui::TextUnformatted("out");
	editor.EndPin();

	ImGui::GetWindowDrawList()->AddCircleFilled(
		inputSocket, 5.0f, IM_COL32(80, 180, 255, 255));
	ImGui::GetWindowDrawList()->AddCircleFilled(
		outputSocket, 5.0f, IM_COL32(120, 230, 140, 255));

	if (ImGui::Button("Delete")) {
		pendingNodeRemovalId_ = node.id;
	}
	if (node.isFrameworkLayer) {
		editor.PopStyleColor(2);
  }
	if (node.externalLibrary) {
		editor.PopStyleColor(2);
	}
}

void QFE::APPLICATION::ProjectGenerator::NodeSettingsWindow()
{
	if (!nodeSettingsOpen_ || selectedNodeId_ == 0) {
		return;
	}

	ProjectNode* node = FindNode(selectedNodeId_);
	if (node == nullptr) {
		selectedNodeId_ = 0;
		nodeSettingsOpen_ = false;
		return;
	}
	EnsureConfigurationData();

	ImGui::SetNextWindowSize(ImVec2(540.0f, 720.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(
		ImVec2(320.0f, 320.0f), ImVec2(FLT_MAX, FLT_MAX));
	bool isOpen = nodeSettingsOpen_;
	if (ImGui::Begin("Node Settings", &isOpen)) {
		ImGui::Text("Directory node: %s", node->name.c_str());
		const std::string directoryPath =
			QFE::ConvertString(node->directoryPath.wstring());
		ImGui::TextWrapped("Path: %s", directoryPath.c_str());
		const ProjectGroup* group = FindGroupForNode(node->id);
		ImGui::TextWrapped("Group: %s", group == nullptr
			? "None" : (group->name.empty() ? "Group" : group->name.c_str()));
		ImGui::Separator();

		if (ImGui::Checkbox("Framework layer", &node->isFrameworkLayer)) {
			RefreshFrameworkOperatingSystems(*node);
		}
		if (node->isFrameworkLayer) {
			const std::string operatingSystemsLabel =
				GetSupportedOperatingSystemsLabel(*node);
			ImGui::TextWrapped("%s", operatingSystemsLabel.c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton("Rescan OS sources")) {
				RefreshFrameworkOperatingSystems(*node);
			}
		}
		ImGui::Separator();
		bool externalLibrary = node->externalLibrary;
		if (ImGui::Checkbox("External library", &externalLibrary)) {
			node->externalLibrary = externalLibrary;
			premakeStatus_ = externalLibrary
				? "External library enabled: warnings are disabled for this node."
				: "External library disabled: strict warnings are enabled for this node.";
		}
		ImGui::SameLine();
		ImGui::TextColored(GetExternalNodeTextColor(),
			"(purple node, warnings disabled)");

		ImGui::TextUnformatted("Premake project name");
		ImGui::InputText("##PremakeProjectName", &node->projectName);
		ImGui::TextUnformatted("Source files and patterns (relative to project, one per line)");
		ImGui::InputTextMultiline("##SourcePatterns", &node->sourcePatterns,
			ImVec2(-FLT_MIN, 110.0f), ImGuiInputTextFlags_AllowTabInput);

		const std::vector<std::string> configurations =
			SplitLines(commonPremakeSettings_.configurations);
		auto drawSettings = [&](const char* id,
			const std::vector<ProjectConfigurationSettings*>& targets) {
			if (targets.empty()) {
				return;
			}
			ImGui::PushID(id);
			bool kindMixed = false;
			for (std::size_t index = 1; index < targets.size(); ++index) {
				kindMixed |= targets[index]->kind != targets.front()->kind;
			}
			const char* kindPreview = kindMixed
				? "<Mixed values>"
				: GetPremakeKindName(targets.front()->kind);
			ImGui::TextUnformatted("Premake kind");
			if (ImGui::BeginCombo("##PremakeKind", kindPreview)) {
				for (int kind = 0; kind < IM_ARRAYSIZE(kPremakeProjectKinds); ++kind) {
					if (ImGui::Selectable(kPremakeProjectKinds[kind])) {
						for (ProjectConfigurationSettings* target : targets) {
							target->kind = static_cast<PremakeProjectKind>(kind);
						}
					}
				}
				ImGui::EndCombo();
			}

			auto drawText = [&](const char* label, const char* widgetId,
				std::string ProjectConfigurationSettings::* member,
				float height) {
				bool mixed = false;
				for (std::size_t index = 1; index < targets.size(); ++index) {
					if (targets[index]->*member != targets.front()->*member) {
						mixed = true;
						break;
					}
				}
				std::string value = mixed ? std::string{} : targets.front()->*member;
				ImGui::TextUnformatted(label);
				if (mixed) {
					ImGui::TextDisabled("<Mixed values>");
				}
				if (ImGui::InputTextMultiline(widgetId, &value,
					ImVec2(-FLT_MIN, height), ImGuiInputTextFlags_AllowTabInput)) {
					for (ProjectConfigurationSettings* target : targets) {
						target->*member = value;
					}
				}
			};
			drawText("Include paths (one path per line)", "##IncludePaths",
				&ProjectConfigurationSettings::includePaths, 82.0f);
			drawText("Defines (one definition per line)", "##Defines",
				&ProjectConfigurationSettings::defines, 72.0f);
			drawText("Build options (one compiler option per line)", "##BuildOptions",
				&ProjectConfigurationSettings::buildOptions, 72.0f);
			drawText("External links (one library per line)", "##ExternalLinks",
				&ProjectConfigurationSettings::externalLinks, 72.0f);
			drawText("Library directories (one path per line)", "##LibraryDirectories",
				&ProjectConfigurationSettings::libraryDirectories, 72.0f);
			drawText("Pre-build event (one command per line)", "##PreBuildEvent",
				&ProjectConfigurationSettings::preBuildEvent, 82.0f);
			drawText("Post-build event (one command per line)", "##PostBuildEvent",
				&ProjectConfigurationSettings::postBuildEvent, 82.0f);
			ImGui::PopID();
		};

		if (ImGui::BeginTabBar("NodeConfigurationTabs")) {
			if (ImGui::BeginTabItem("All Configurations")) {
				std::vector<ProjectConfigurationSettings*> targets;
				for (const std::string& configuration : configurations) {
					targets.push_back(&node->configurationSettings.at(configuration));
				}
				drawSettings("AllConfigurations", targets);
				ImGui::EndTabItem();
			}
			for (const std::string& configuration : configurations) {
				if (ImGui::BeginTabItem(configuration.c_str())) {
					drawSettings(configuration.c_str(), {
						&node->configurationSettings.at(configuration) });
					ImGui::EndTabItem();
				}
			}
			ImGui::EndTabBar();
		}
	}
	ImGui::End();

	if (!isOpen) {
		nodeSettingsOpen_ = false;
		selectedNodeId_ = 0;
		if (nodeEditorFramework_.IsInitialized()) {
			nodeEditorFramework_.ClearSelection();
		}
	}
}

void QFE::APPLICATION::ProjectGenerator::HandleSelectionChanged(
	const std::vector<QFE::FRAMEWORK::NodeEditorFramework::NodeId>&
		selectedEditorNodes,
	const std::vector<QFE::FRAMEWORK::NodeEditorFramework::LinkId>&
		selectedEditorLinks)
{
	selectedNodeIdsForContextMenu_.clear();
	selectedLinkIdsForContextMenu_.clear();
	selectedGroupIdsForContextMenu_.clear();
	for (const auto selectedEditorNode : selectedEditorNodes) {
		const std::uint64_t nodeId = DecodeNodeEditorNodeId(selectedEditorNode);
		if (nodeId != 0 && FindNode(nodeId) != nullptr) {
			selectedNodeIdsForContextMenu_.push_back(nodeId);
			continue;
		}
		const std::uint64_t groupId = DecodeNodeEditorGroupId(selectedEditorNode);
		if (groupId != 0 && FindGroup(groupId) != nullptr) {
			selectedGroupIdsForContextMenu_.push_back(groupId);
		}
	}
	for (const auto selectedEditorLink : selectedEditorLinks) {
		const std::uint64_t linkId = DecodeNodeEditorLinkId(selectedEditorLink);
		if (linkId != 0 && FindLink(linkId) != nullptr) {
			selectedLinkIdsForContextMenu_.push_back(linkId);
		}
	}

	if (!selectedGroupIdsForContextMenu_.empty()) {
		selectedGroupId_ = selectedGroupIdsForContextMenu_.front();
		groupSettingsOpen_ = true;
		selectedNodeId_ = 0;
		selectedLinkId_ = 0;
		nodeSettingsOpen_ = false;
		linkSettingsOpen_ = false;
	} else if (!selectedNodeIdsForContextMenu_.empty()) {
		selectedGroupId_ = 0;
		groupSettingsOpen_ = false;
		selectedLinkId_ = 0;
		linkSettingsOpen_ = false;
		selectedNodeId_ = selectedNodeIdsForContextMenu_.front();
		nodeSettingsOpen_ = true;
	} else if (!selectedLinkIdsForContextMenu_.empty()) {
		selectedGroupId_ = 0;
		groupSettingsOpen_ = false;
		selectedNodeId_ = 0;
		nodeSettingsOpen_ = false;
		selectedLinkId_ = selectedLinkIdsForContextMenu_.front();
		linkSettingsOpen_ = true;
	} else {
		selectedNodeId_ = 0;
		nodeSettingsOpen_ = false;
		selectedLinkId_ = 0;
		linkSettingsOpen_ = false;
		selectedGroupId_ = 0;
		groupSettingsOpen_ = false;
	}
}

bool QFE::APPLICATION::ProjectGenerator::TryGetNodeForPin(
	QFE::FRAMEWORK::NodeEditorFramework::PinId pinId,
	std::uint64_t& nodeId, bool& isOutput) const
{
	for (const ProjectNode& node : nodes_) {
		if (pinId == ToInputPinId(node.id)) {
			nodeId = node.id;
			isOutput = false;
			return true;
		}
		if (pinId == ToOutputPinId(node.id)) {
			nodeId = node.id;
			isOutput = true;
			return true;
		}
	}
	return false;
}

bool QFE::APPLICATION::ProjectGenerator::LinkExists(
	std::uint64_t sourceNodeId, std::uint64_t targetNodeId) const
{
	return std::any_of(
		links_.begin(), links_.end(),
		[sourceNodeId, targetNodeId](const ProjectLink& link) {
			return link.sourceNodeId == sourceNodeId &&
				link.targetNodeId == targetNodeId;
		});
}

bool QFE::APPLICATION::ProjectGenerator::WouldCreateCycle(
	std::uint64_t sourceNodeId, std::uint64_t targetNodeId) const
{
	return sourceNodeId == targetNodeId || HasPath(targetNodeId, sourceNodeId);
}

bool QFE::APPLICATION::ProjectGenerator::HasPath(
	std::uint64_t startNodeId, std::uint64_t targetNodeId) const
{
	std::vector<std::uint64_t> pendingNodes{ startNodeId };
	std::unordered_set<std::uint64_t> visited;

	while (!pendingNodes.empty()) {
		const std::uint64_t currentNodeId = pendingNodes.back();
		pendingNodes.pop_back();
		if (!visited.insert(currentNodeId).second) {
			continue;
		}
		if (currentNodeId == targetNodeId) {
			return true;
		}

		for (const ProjectLink& link : links_) {
			if (link.sourceNodeId == currentNodeId) {
				pendingNodes.push_back(link.targetNodeId);
			}
		}
	}

	return false;
}

void QFE::APPLICATION::ProjectGenerator::CollectDependencyClosure(
	std::uint64_t targetNodeId,
	std::vector<std::uint64_t>& dependencyNodeIds,
	std::unordered_set<std::uint64_t>& visitedNodeIds) const
{
	for (const ProjectLink& link : links_) {
		if (link.targetNodeId != targetNodeId ||
			link.sourceNodeId == targetNodeId) {
			continue;
		}
		if (!visitedNodeIds.insert(link.sourceNodeId).second) {
			continue;
		}

		dependencyNodeIds.push_back(link.sourceNodeId);
		if (InheritsDependencies(link.dependencyMode)) {
			CollectDependencyClosure(link.sourceNodeId, dependencyNodeIds,
				visitedNodeIds);
		}
	}
}

void QFE::APPLICATION::ProjectGenerator::SimplifyDependencyLinks()
{
	std::unordered_set<std::uint64_t> redundantLinkIds;
	for (const ProjectLink& candidate : links_) {
		std::vector<std::uint64_t> pendingNodes{ candidate.sourceNodeId };
		std::unordered_set<std::uint64_t> visitedNodeIds;
		bool hasAlternatePath = false;

		while (!pendingNodes.empty() && !hasAlternatePath) {
			const std::uint64_t currentNodeId = pendingNodes.back();
			pendingNodes.pop_back();
			if (!visitedNodeIds.insert(currentNodeId).second) {
				continue;
			}

			for (const ProjectLink& link : links_) {
				if (link.id == candidate.id ||
					link.sourceNodeId != currentNodeId) {
					continue;
				}
				if (link.targetNodeId == candidate.targetNodeId) {
					hasAlternatePath = true;
					break;
				}
				if (InheritsDependencies(link.dependencyMode)) {
					pendingNodes.push_back(link.targetNodeId);
				}
			}
		}

		if (hasAlternatePath) {
			redundantLinkIds.insert(candidate.id);
		}
	}

	links_.erase(
		std::remove_if(
			links_.begin(), links_.end(),
			[&redundantLinkIds](const ProjectLink& link) {
				return redundantLinkIds.contains(link.id);
			}),
		links_.end());
}

void QFE::APPLICATION::ProjectGenerator::LoadRootPremake()
{
	if (directoryManager_.GetLootDirectory().empty()) {
		premakeStatus_ = "Select a root directory first.";
		return;
	}
	if (directoryManager_.GetScanState() == DirectoryScanState::Scanning) {
		premakeStatus_ = "Wait for the root directory scan to finish.";
		return;
	}

	const std::filesystem::path rootPath =
		NormalizePath(QFE::ConvertString(directoryManager_.GetLootDirectory()));
	const std::filesystem::path rootPremakePath = rootPath / "premake5.lua";
	std::error_code fileError;
	if (!std::filesystem::is_regular_file(rootPremakePath, fileError)) {
		premakeStatus_ = "Root premake5.lua was not found.";
		return;
	}

	std::vector<ParsedPremakeProject> projects;
	std::unordered_set<std::string> visitedFiles;
	std::size_t missingIncludeCount = 0;
	LoadPremakeFileRecursive(rootPremakePath, projects, visitedFiles,
		missingIncludeCount, {});
	if (projects.empty()) {
		premakeStatus_ = "No project declarations were found in the root Premake scripts.";
		return;
	}

	// Match scripts referenced by the root to scanned directory nodes and add
	// projects that have not yet been added.
	for (const ParsedPremakeProject& project : projects) {
		const std::filesystem::path projectPath = NormalizePath(project.directoryPath);
		for (const DirectoryEntry& directory : directoryManager_.GetDirectories()) {
			if (NormalizePath(directory.absolutePath) == projectPath) {
				AddNodeForDirectory(directory, false);
				break;
			}
		}
	}

	std::unordered_map<std::string, std::uint64_t> nodeIdsByPath;
	for (const ProjectNode& node : nodes_) {
		nodeIdsByPath[NormalizePath(node.directoryPath).generic_string()] = node.id;
	}

	std::unordered_set<std::string> appliedProjectPaths;
	std::size_t matchedProjectCount = 0;
	for (const ParsedPremakeProject& project : projects) {
		const std::string pathKey = NormalizePath(project.directoryPath).generic_string();
		const auto nodeId = nodeIdsByPath.find(pathKey);
		if (nodeId == nodeIdsByPath.end() ||
			!appliedProjectPaths.insert(pathKey).second) {
			continue;
		}

		ProjectNode* node = FindNode(nodeId->second);
		if (node == nullptr) {
			continue;
		}
		node->projectName = project.name;
		node->kind = project.kind;
		if (project.isFrameworkLayer) {
			node->isFrameworkLayer = true;
		}
		node->includePaths = JoinLines(project.includePaths);
		node->preBuildEvent = JoinLines(project.preBuildCommands);
		node->postBuildEvent = JoinLines(project.postBuildCommands);
		node->externalLinks.clear();
		node->libraryDirectories.clear();
		++matchedProjectCount;
	}

	// Import Premake group declarations. During import, Premake is authoritative;
	// remove groups and members that no longer exist there.
	groups_.clear();
	nextGroupId_ = 1;
	for (const ParsedPremakeProject& project : projects) {
		const std::string groupName = Trim(project.groupName);
		if (groupName.empty()) {
			continue;
		}
		const std::string pathKey =
			NormalizePath(project.directoryPath).generic_string();
		const auto nodeId = nodeIdsByPath.find(pathKey);
		if (nodeId == nodeIdsByPath.end()) {
			continue;
		}

		ProjectGroup* group = nullptr;
		for (ProjectGroup& candidate : groups_) {
			if (candidate.name == groupName) {
				group = &candidate;
				break;
			}
		}
		if (group == nullptr) {
			groups_.push_back({});
			group = &groups_.back();
			group->id = nextGroupId_++;
			group->name = groupName;
			group->needsBoundsUpdate = true;
		}
		if (std::find(group->nodeIds.begin(), group->nodeIds.end(), nodeId->second) ==
			group->nodeIds.end()) {
			group->nodeIds.push_back(nodeId->second);
		}
	}
	for (ProjectGroup& group : groups_) {
		UpdateGroupBounds(group);
	}
	selectedGroupId_ = 0;
	groupSettingsOpen_ = false;

	// project.links { "Provider" } means this project depends on Provider.
	// Connect Provider's output pin to this project's input pin.
	std::unordered_map<std::string, std::uint64_t> nodeIdsByProjectName;
	for (const ProjectNode& node : nodes_) {
		const std::string projectName = node.projectName.empty()
			? node.name
			: node.projectName;
		nodeIdsByProjectName[projectName] = node.id;
	}

	links_.clear();
	nextLinkId_ = 1;
	for (const ParsedPremakeProject& project : projects) {
		const auto target = nodeIdsByProjectName.find(project.name);
		if (target == nodeIdsByProjectName.end()) {
			continue;
		}
		ProjectNode* targetNode = FindNode(target->second);
		if (targetNode == nullptr) {
			continue;
		}
		for (const ParsedPremakeProject::FilteredValue& dependency : project.links) {
			const auto source = nodeIdsByProjectName.find(dependency.value);
			if (source == nodeIdsByProjectName.end()) {
				if (!dependency.value.empty()) {
					targetNode->externalLinks.push_back({
						dependency.filter, dependency.value });
				}
				continue;
			}
			if (source->second == target->second ||
				LinkExists(source->second, target->second) ||
				WouldCreateCycle(source->second, target->second)) {
				continue;
			}
			links_.push_back({ nextLinkId_++, source->second, target->second });
		}
		for (const ParsedPremakeProject::FilteredValue& directory :
			project.libraryDirectories) {
			if (!directory.value.empty()) {
				targetNode->libraryDirectories.push_back({
					directory.filter, directory.value });
			}
		}
	}
	for (ProjectNode& node : nodes_) {
		node.configurationSettings.clear();
	}
	EnsureConfigurationData();
	for (const ParsedPremakeProject& project : projects) {
		const auto nodeId = nodeIdsByPath.find(
			NormalizePath(project.directoryPath).generic_string());
		if (nodeId == nodeIdsByPath.end()) {
			continue;
		}
		ProjectNode* node = FindNode(nodeId->second);
		if (node == nullptr) {
			continue;
		}
		for (const std::string& configuration :
			SplitLines(commonPremakeSettings_.configurations)) {
			ProjectConfigurationSettings& settings =
				node->configurationSettings.at(configuration);
			settings.kind = project.kind;
			for (const ParsedPremakeProject::FilteredValue& kind : project.kinds) {
				if (Trim(kind.filter).empty() ||
					IsConfigurationFilterFor(kind.filter, configuration)) {
					settings.kind = ParsePremakeKind(kind.value);
				}
			}
			auto collectFiltered = [&](const auto& values) {
				std::vector<std::string> matchingValues;
				for (const ParsedPremakeProject::FilteredValue& value : values) {
					if (Trim(value.filter).empty() ||
						IsConfigurationFilterFor(value.filter, configuration)) {
						matchingValues.push_back(value.value);
					}
				}
				return JoinLines(matchingValues);
			};
			settings.includePaths = collectFiltered(project.filteredIncludePaths);
			settings.defines = collectFiltered(project.defines);
			settings.preBuildEvent =
				collectFiltered(project.filteredPreBuildCommands);
			settings.postBuildEvent =
				collectFiltered(project.filteredPostBuildCommands);
		}
	}
	const std::size_t importedLinkCountBeforeSimplification = links_.size();
	SimplifyDependencyLinks();
	const std::size_t simplifiedLinkCount =
		importedLinkCountBeforeSimplification - links_.size();
	for (ProjectNode& node : nodes_) {
		RefreshFrameworkOperatingSystems(node);
	}

	std::ostringstream status;
	status << "Loaded " << visitedFiles.size() << " Premake file(s), matched "
		<< matchedProjectCount << "/" << projects.size() << " project(s), imported "
		<< links_.size() << " direct link(s), " << groups_.size() << " group(s).";
	if (simplifiedLinkCount != 0) {
		status << " Omitted " << simplifiedLinkCount
			<< " redundant transitive link(s).";
	}
	if (missingIncludeCount != 0) {
		status << " Missing include(s): " << missingIncludeCount << ".";
	}
	premakeStatus_ = status.str();
}

void QFE::APPLICATION::ProjectGenerator::LoadSolution(
	const ProjectGeneratorSystemCore& coreSystem)
{
	if (coreSystem.windowManager == nullptr) {
		premakeStatus_ = "Window manager is not available.";
		return;
	}

	std::wstring selectedSolutionPath;
	const std::wstring initialDirectory = directoryManager_.GetLootDirectory().empty()
		? std::wstring()
		: QFE::ConvertString(directoryManager_.GetLootDirectory());
	if (!QFE::FRAMEWORK::RequestGetFilePathFromUser(
		*coreSystem.windowManager, L"Visual Studio Solution (*.sln)", L"*.sln",
		selectedSolutionPath, initialDirectory)) {
		return;
	}
	LoadSolution(QFE::ConvertString(selectedSolutionPath));
}

void QFE::APPLICATION::ProjectGenerator::LoadSolution(
	const std::filesystem::path& solutionPath)
{
	const std::filesystem::path normalizedSolutionPath = NormalizePath(solutionPath);
	if (ToLowerAscii(normalizedSolutionPath.extension().generic_string()) != ".sln") {
		premakeStatus_ = "The selected file is not a .sln solution.";
		return;
	}

	ParsedSolution solution;
	if (!ParseSolution(normalizedSolutionPath, solution)) {
		premakeStatus_ = "Could not parse the selected Visual Studio solution.";
		return;
	}

	const std::filesystem::path solutionDirectory =
		normalizedSolutionPath.parent_path();
	std::unordered_map<std::string, const ParsedSolutionProject*> projectsByGuid;
	for (const ParsedSolutionProject& project : solution.projects) {
		projectsByGuid[project.guid] = &project;
	}

	std::vector<ProjectNode> importedNodes;
	std::unordered_map<std::string, std::uint64_t> nodeIdsByGuid;
	std::unordered_map<std::string, std::uint64_t> nodeIdsByPath;
	std::unordered_map<std::string, ParsedVisualStudioProject> detailsByGuid;
	std::unordered_map<std::string, std::string> folderByGuid;
	std::size_t skippedProjectCount = 0;
	for (const ParsedSolutionProject& project : solution.projects) {
		if (project.isSolutionFolder) {
			continue;
		}
		const std::filesystem::path projectPath = NormalizePath(
			solutionDirectory / project.relativePath);
		if (ToLowerAscii(projectPath.extension().generic_string()) != ".vcxproj") {
			++skippedProjectCount;
			continue;
		}
		std::error_code error;
		if (!std::filesystem::is_regular_file(projectPath, error)) {
			++skippedProjectCount;
			continue;
		}

		const ParsedVisualStudioProject details =
			ParseVisualStudioProject(projectPath, solutionDirectory);
		ProjectNode node;
		node.id = static_cast<std::uint64_t>(importedNodes.size()) + 1;
		node.name = project.name;
		node.projectName = project.name;
		node.directoryPath = projectPath.parent_path();
		node.kind = details.kind;
		const std::string relativeDirectory = ToLowerAscii(
			project.relativePath.parent_path().generic_string());
		node.isFrameworkLayer = relativeDirectory.starts_with("engine/framework/") ||
			relativeDirectory == "engine/framework";
		const std::string folderPath = GetSolutionFolderPath(
			project.guid, solution, projectsByGuid);
		node.externalLibrary =
			ToLowerAscii(folderPath).starts_with("external") ||
			relativeDirectory.starts_with("externals/") ||
			relativeDirectory == "externals";
		node.initialPosition = ImVec2(
			40.0f + static_cast<float>(importedNodes.size() % 6) * 260.0f,
			40.0f + static_cast<float>(importedNodes.size() / 6) * 180.0f);
		RefreshFrameworkOperatingSystems(node);

		nodeIdsByGuid[project.guid] = node.id;
		nodeIdsByPath[NormalizePathKey(projectPath)] = node.id;
		detailsByGuid.emplace(project.guid, details);
		folderByGuid[project.guid] = folderPath;
		importedNodes.push_back(std::move(node));
	}

	if (importedNodes.empty()) {
		premakeStatus_ = "The solution contains no loadable C++ projects.";
		return;
	}

	struct ImportedDependency {
		std::uint64_t nodeId = 0;
		std::string projectName;
	};
	struct ImportedProjectDependencies {
		std::uint64_t targetNodeId = 0;
		std::string projectName;
		std::vector<ImportedDependency> dependencies;
	};
	std::unordered_map<std::uint64_t, std::string> projectNamesByNodeId;
	for (const ProjectNode& node : importedNodes) {
		projectNamesByNodeId[node.id] = node.projectName;
	}

	// First collect every dependency name and ID for every project. Generated
	// Visual Studio projects can contain both direct and transitive references,
	// so link creation must wait until the complete dependency sets are known.
	std::vector<ImportedProjectDependencies> importedDependencySets;
	for (const ParsedSolutionProject& project : solution.projects) {
		const auto target = nodeIdsByGuid.find(project.guid);
		if (target == nodeIdsByGuid.end()) {
			continue;
		}
		ImportedProjectDependencies dependencySet;
		dependencySet.targetNodeId = target->second;
		dependencySet.projectName = project.name;
		std::unordered_set<std::uint64_t> knownDependencyIds;
		auto addDependency = [&](std::uint64_t sourceNodeId) {
			if (sourceNodeId == 0 || sourceNodeId == target->second ||
				!knownDependencyIds.insert(sourceNodeId).second) {
				return;
			}
			dependencySet.dependencies.push_back({
				sourceNodeId, projectNamesByNodeId[sourceNodeId] });
		};
		for (const std::string& dependencyGuid : project.dependencies) {
			const auto source = nodeIdsByGuid.find(dependencyGuid);
			if (source != nodeIdsByGuid.end()) {
				addDependency(source->second);
			}
		}

		const auto details = detailsByGuid.find(project.guid);
		if (details != detailsByGuid.end()) {
			for (const std::string& dependencyGuid :
				details->second.referencedProjectGuids) {
				const auto source = nodeIdsByGuid.find(dependencyGuid);
				if (source != nodeIdsByGuid.end()) {
					addDependency(source->second);
				}
			}
			for (const std::filesystem::path& dependencyPath :
				details->second.referencedProjectPaths) {
				const auto source = nodeIdsByPath.find(
					NormalizePathKey(dependencyPath));
				if (source != nodeIdsByPath.end()) {
					addDependency(source->second);
				}
			}
		}
		importedDependencySets.push_back(std::move(dependencySet));
	}

	std::unordered_map<std::uint64_t, std::size_t> dependencyCounts;
	for (const ImportedProjectDependencies& dependencySet :
		importedDependencySets) {
		dependencyCounts[dependencySet.targetNodeId] =
			dependencySet.dependencies.size();
	}
	std::sort(importedDependencySets.begin(), importedDependencySets.end(),
		[](const ImportedProjectDependencies& left,
			const ImportedProjectDependencies& right) {
			if (left.dependencies.size() != right.dependencies.size()) {
				return left.dependencies.size() < right.dependencies.size();
			}
			return ToLowerAscii(left.projectName) < ToLowerAscii(right.projectName);
		});

	std::vector<ProjectLink> importedLinks;
	for (ImportedProjectDependencies& dependencySet : importedDependencySets) {
		std::sort(dependencySet.dependencies.begin(),
			dependencySet.dependencies.end(),
			[&dependencyCounts](const ImportedDependency& left,
				const ImportedDependency& right) {
				const std::size_t leftCount = dependencyCounts.at(left.nodeId);
				const std::size_t rightCount = dependencyCounts.at(right.nodeId);
				if (leftCount != rightCount) {
					return leftCount < rightCount;
				}
				return ToLowerAscii(left.projectName) <
					ToLowerAscii(right.projectName);
			});
		for (const ImportedDependency& dependency : dependencySet.dependencies) {
			importedLinks.push_back({
				static_cast<std::uint64_t>(importedLinks.size()) + 1,
				dependency.nodeId, dependencySet.targetNodeId });
		}
	}

	std::vector<ProjectGroup> importedGroups;
	std::unordered_map<std::string, std::size_t> groupIndexByName;
	for (const ParsedSolutionProject& project : solution.projects) {
		const auto nodeId = nodeIdsByGuid.find(project.guid);
		if (nodeId == nodeIdsByGuid.end()) {
			continue;
		}
		const std::string& folderName = folderByGuid[project.guid];
		if (folderName.empty()) {
			continue;
		}
		auto [iterator, inserted] = groupIndexByName.emplace(
			folderName, importedGroups.size());
		if (inserted) {
			ProjectGroup group;
			group.id = static_cast<std::uint64_t>(importedGroups.size()) + 1;
			group.name = folderName;
			group.needsBoundsUpdate = true;
			importedGroups.push_back(std::move(group));
		}
		importedGroups[iterator->second].nodeIds.push_back(nodeId->second);
	}

	if (directoryManager_.GetScanState() == DirectoryScanState::Scanning) {
		premakeStatus_ =
			"Wait for the current directory scan to finish before loading a solution.";
		return;
	}
	const std::string solutionDirectoryString =
		QFE::ConvertString(solutionDirectory.wstring());
	const bool solutionDirectoryChanged =
		directoryManager_.GetLootDirectory().empty() ||
		NormalizePathKey(QFE::ConvertString(directoryManager_.GetLootDirectory())) !=
		NormalizePathKey(solutionDirectory);
	if (solutionDirectoryChanged &&
		!directoryManager_.SetLootDirectory(solutionDirectoryString)) {
		premakeStatus_ = "Could not scan the solution directory.";
		return;
	}

	nodes_ = std::move(importedNodes);
	links_ = std::move(importedLinks);
	groups_ = std::move(importedGroups);
	const std::size_t importedLinkCountBeforeSimplification = links_.size();
	SimplifyDependencyLinks();
	const std::size_t simplifiedLinkCount =
		importedLinkCountBeforeSimplification - links_.size();
	nextNodeId_ = static_cast<std::uint64_t>(nodes_.size()) + 1;
	nextLinkId_ = 1;
	for (const ProjectLink& link : links_) {
		nextLinkId_ = std::max(nextLinkId_, link.id + 1);
	}
	nextGroupId_ = static_cast<std::uint64_t>(groups_.size()) + 1;
	selectedNodeId_ = 0;
	selectedLinkId_ = 0;
	selectedGroupId_ = 0;
	nodeSettingsOpen_ = false;
	linkSettingsOpen_ = false;
	groupSettingsOpen_ = false;
	commonPremakeSettings_.workspaceName =
		QFE::ConvertString(normalizedSolutionPath.stem().wstring());
	if (!solution.configurations.empty()) {
		commonPremakeSettings_.configurations = JoinLines(solution.configurations);
	}
	commonPremakeSettings_.configurationSettings.clear();
	for (ProjectNode& node : nodes_) {
		node.configurationSettings.clear();
	}
	EnsureConfigurationData();
	for (const ParsedSolutionProject& project : solution.projects) {
		const auto nodeId = nodeIdsByGuid.find(project.guid);
		const auto details = detailsByGuid.find(project.guid);
		if (nodeId == nodeIdsByGuid.end() || details == detailsByGuid.end()) {
			continue;
		}
		ProjectNode* node = FindNode(nodeId->second);
		if (node == nullptr) {
			continue;
		}
		for (const auto& [configuration, importedSettings] :
			details->second.configurationSettings) {
			auto settings = node->configurationSettings.find(configuration);
			if (settings == node->configurationSettings.end()) {
				settings = std::find_if(node->configurationSettings.begin(),
					node->configurationSettings.end(),
					[&configuration](const auto& candidate) {
						return ToLowerAscii(candidate.first) ==
							ToLowerAscii(configuration);
					});
			}
			if (settings == node->configurationSettings.end()) {
				continue;
			}
			settings->second.includePaths = importedSettings.includePaths;
			settings->second.defines = importedSettings.defines;
		}
	}
	ArrangeNodesLeftToRight();
	for (ProjectGroup& group : groups_) {
		UpdateGroupBounds(group);
	}

	std::ostringstream status;
	status << "Loaded solution " << normalizedSolutionPath.filename().string()
		<< ": " << nodes_.size() << " C++ project(s), " << links_.size()
		<< " dependency link(s), " << groups_.size() << " solution folder(s).";
	if (simplifiedLinkCount != 0) {
		status << " Omitted " << simplifiedLinkCount
			<< " redundant transitive link(s).";
	}
	if (skippedProjectCount != 0) {
		status << " Skipped " << skippedProjectCount
			<< " missing or non-C++ project(s).";
	}
	premakeStatus_ = status.str();
}


void QFE::APPLICATION::ProjectGenerator::GenerateCentralPremake()
{
	if (directoryManager_.GetLootDirectory().empty()) {
		premakeStatus_ = "Select a root directory first.";
		return;
	}
	if (nodes_.empty()) {
		premakeStatus_ = "Add at least one node before generating Premake.";
		return;
	}
	EnsureConfigurationData();
	SynchronizeGroupMembership();

	const std::filesystem::path rootPath = NormalizePath(
		QFE::ConvertString(directoryManager_.GetLootDirectory()));
	const std::vector<std::string> configurations =
		SplitLines(commonPremakeSettings_.configurations);
	std::unordered_map<std::uint64_t, std::string> projectNames;
	std::unordered_set<std::string> usedProjectNames;
	for (const ProjectNode& node : nodes_) {
		std::string name = Trim(node.projectName).empty() ? node.name :
			Trim(node.projectName);
		if (!usedProjectNames.insert(name).second) {
			name += "_" + std::to_string(node.id);
			usedProjectNames.insert(name);
		}
		projectNames[node.id] = std::move(name);
	}

	auto relativeToRoot = [&rootPath](const std::filesystem::path& pathValue) {
		std::error_code error;
		const std::filesystem::path relative = std::filesystem::relative(
			NormalizePath(pathValue), rootPath, error);
		if (error || relative.empty()) {
			return std::string(".");
		}
		return relative.generic_string();
	};
	auto writeStringList = [](std::ostream& output, const char* setting,
		const std::vector<std::string>& values, const char* indent = "    ") {
		std::vector<std::string> nonEmpty;
		for (const std::string& value : values) {
			if (!Trim(value).empty()) {
				nonEmpty.push_back(Trim(value));
			}
		}
		if (nonEmpty.empty()) {
			return;
		}
		output << indent << setting << " {\n";
		for (const std::string& value : nonEmpty) {
			output << indent << "    \"" << EscapeLuaString(value) << "\",\n";
		}
		output << indent << "}\n";
	};
	auto writeExpressionList = [](std::ostream& output, const char* setting,
		const std::vector<std::string>& values, const char* indent = "    ") {
		std::vector<std::string> nonEmpty;
		for (const std::string& value : values) {
			if (!Trim(value).empty()) {
				nonEmpty.push_back(Trim(value));
			}
		}
		if (nonEmpty.empty()) {
			return;
		}
		output << indent << setting << " {\n";
		for (const std::string& value : nonEmpty) {
			output << indent << "    " << value << ",\n";
		}
		output << indent << "}\n";
	};
	const std::string legacyBuildRoot = (rootPath / "build").generic_string();
	auto resolvePath = [&rootPath, &legacyBuildRoot](const std::string& value) {
		const std::string trimmed = Trim(value);
		if (trimmed.empty()) {
			return std::string{};
		}
		if (trimmed.find("path.") != std::string::npos) {
			return trimmed;
		}
		std::string resolved = trimmed;
		const std::string workspaceToken = "%{wks.location}";
		std::size_t tokenPosition = resolved.find(workspaceToken);
		while (tokenPosition != std::string::npos) {
			std::string sourceCandidate = resolved;
			sourceCandidate.replace(tokenPosition, workspaceToken.size(),
				rootPath.generic_string());
			std::string legacyBuildCandidate = resolved;
			legacyBuildCandidate.replace(tokenPosition, workspaceToken.size(),
				legacyBuildRoot);
			std::error_code sourceError;
			std::error_code legacyBuildError;
			const bool sourceExists = std::filesystem::exists(
				NormalizePath(QFE::ConvertString(sourceCandidate)), sourceError);
			const bool legacyBuildExists = std::filesystem::exists(
				NormalizePath(QFE::ConvertString(legacyBuildCandidate)),
				legacyBuildError);
			const std::string& replacement =
				legacyBuildExists && !sourceExists
				? legacyBuildRoot
				: rootPath.generic_string();
			resolved.replace(tokenPosition, workspaceToken.size(), replacement);
			tokenPosition = resolved.find(workspaceToken,
				tokenPosition + replacement.size());
		}
		if (resolved.find("%{") != std::string::npos) {
			return "\"" + EscapeLuaString(resolved) + "\"";
		}
		if (resolved.find("$(") != std::string::npos) {
			return "\"" + EscapeLuaString(resolved) + "\"";
		}
		std::filesystem::path path = QFE::ConvertString(resolved);
		if (!path.is_absolute()) {
			path = rootPath / path;
		}
		std::error_code error;
		const std::filesystem::path relative = std::filesystem::relative(
			NormalizePath(path), rootPath, error);
		const std::string relativeString = relative.generic_string();
		if (!error && !relativeString.empty()) {
			return "path.join(QFE_PROJECT_ROOT, \"" +
				EscapeLuaString(relativeString) + "\")";
		}
		return "\"" + EscapeLuaString(NormalizePath(path).generic_string()) + "\"";
	};
	auto resolvePaths = [&resolvePath](const std::string& values) {
		std::vector<std::string> result;
		for (const std::string& value : SplitLines(values)) {
			const std::string expression = resolvePath(value);
			if (!expression.empty()) {
				result.push_back(expression);
			}
		}
		return result;
	};
	auto beginFilter = [](std::ostream& output, const std::string& configuration) {
		output << "    filter \"configurations:"
			<< EscapeLuaString(configuration) << "\"\n";
	};
	auto endFilters = [](std::ostream& output) { output << "    filter {}\n"; };
	auto commonSameString = [&](std::string PremakeConfigurationSettings::* member) {
		const std::string& first = commonPremakeSettings_.configurationSettings.at(
			configurations.front()).*member;
		return std::all_of(configurations.begin() + 1, configurations.end(),
			[&](const std::string& configuration) {
				return commonPremakeSettings_.configurationSettings.at(
					configuration).*member == first;
			});
	};
	auto emitCommonConfigurationSettings = [&](std::ostream& destination) {
		auto emitScalar = [&](const char* setting,
			std::string PremakeConfigurationSettings::* member,
			bool pathExpression = false) {
			auto valueFor = [&](const std::string& configuration) {
				const std::string& value =
					commonPremakeSettings_.configurationSettings.at(
						configuration).*member;
				return pathExpression ? resolvePath(value) :
					("\"" + EscapeLuaString(Trim(value)) + "\"");
			};
			if (commonSameString(member)) {
				const std::string value = valueFor(configurations.front());
				if (!value.empty() && value != "\"\"") {
					destination << "    " << setting << " (" << value << ")\n";
				}
				return;
			}
			for (const std::string& configuration : configurations) {
				beginFilter(destination, configuration);
				const std::string value = valueFor(configuration);
				if (!value.empty() && value != "\"\"") {
					destination << "        " << setting << " (" << value << ")\n";
				}
			}
			endFilters(destination);
		};
		auto emitList = [&](const char* setting,
			std::string PremakeConfigurationSettings::* member,
			bool paths = false) {
			auto valuesFor = [&](const std::string& configuration) {
				const std::string& values =
					commonPremakeSettings_.configurationSettings.at(
						configuration).*member;
				return paths ? resolvePaths(values) : SplitLines(values);
			};
			if (commonSameString(member)) {
				const auto values = valuesFor(configurations.front());
				if (paths) writeExpressionList(destination, setting, values);
				else writeStringList(destination, setting, values);
				return;
			}
			for (const std::string& configuration : configurations) {
				beginFilter(destination, configuration);
				const auto values = valuesFor(configuration);
				if (paths) writeExpressionList(destination, setting, values, "        ");
				else writeStringList(destination, setting, values, "        ");
			}
			endFilters(destination);
		};
		auto emitFlags = [&]() {
			auto valuesFor = [&](const std::string& configuration) {
				return SplitLines(commonPremakeSettings_.configurationSettings.at(
					configuration).flags);
			};
			auto emitValues = [&](const std::vector<std::string>& values,
				const char* indent) {
				std::vector<std::string> legacyFlags;
				bool multiProcessorCompile = false;
				for (const std::string& value : values) {
					std::string normalizedValue = Trim(value);
					std::transform(normalizedValue.begin(), normalizedValue.end(),
						normalizedValue.begin(), [](unsigned char character) {
							return static_cast<char>(std::tolower(character));
						});
					if (normalizedValue == "multiprocessorcompile") {
						multiProcessorCompile = true;
					} else {
						legacyFlags.push_back(value);
					}
				}
				if (multiProcessorCompile) {
					destination << indent <<
						"multiprocessorcompile \"On\"\n";
				}
				writeStringList(destination, "flags", legacyFlags, indent);
			};
			if (commonSameString(&PremakeConfigurationSettings::flags)) {
				emitValues(valuesFor(configurations.front()), "    ");
				return;
			}
			for (const std::string& configuration : configurations) {
				beginFilter(destination, configuration);
				emitValues(valuesFor(configuration), "        ");
			}
			endFilters(destination);
		};

		emitScalar("architecture", &PremakeConfigurationSettings::architecture);
		emitScalar("cppdialect", &PremakeConfigurationSettings::cppDialect);
		const bool staticRuntimeSame = std::all_of(
			configurations.begin() + 1, configurations.end(),
			[&](const std::string& configuration) {
				return commonPremakeSettings_.configurationSettings.at(
					configuration).staticRuntime ==
					commonPremakeSettings_.configurationSettings.at(
						configurations.front()).staticRuntime;
			});
		if (staticRuntimeSame) {
			destination << "    staticruntime \"" <<
				(commonPremakeSettings_.configurationSettings.at(
					configurations.front()).staticRuntime ? "on" : "off") << "\"\n";
		} else {
			for (const std::string& configuration : configurations) {
				beginFilter(destination, configuration);
				destination << "        staticruntime \"" <<
					(commonPremakeSettings_.configurationSettings.at(
						configuration).staticRuntime ? "on" : "off") << "\"\n";
			}
			endFilters(destination);
		}
		emitScalar("runtime", &PremakeConfigurationSettings::runtime);
		emitScalar("optimize", &PremakeConfigurationSettings::optimize);
		emitScalar("symbols", &PremakeConfigurationSettings::symbols);
		emitScalar("debugdir", &PremakeConfigurationSettings::debugDirectory, true);
		// Keep generated projects strict and consistent. These are emitted at
		// project scope as well as workspace scope so every generated target
		// keeps the policy when Premake creates the Visual Studio projects.
		destination << "    warnings \"Extra\"\n";
		destination << "    externalwarnings \"Off\"\n";
		destination << "    fatalwarnings \"All\"\n";
		emitFlags();
		emitList("buildoptions", &PremakeConfigurationSettings::buildOptions);
		// Premake exposes ExternalIncludePath to Visual Studio project metadata,
		// but MSBuild does not pass it to cl.exe as /external:I on all toolset
		// versions. Add the compiler options explicitly so bundled headers are
		// actually classified as external during compilation.
		destination << "    buildoptions {\n";
		destination << "        \"/external:I\" .. path.join(QFE_PROJECT_ROOT, \"externals\"),\n";
		destination << "        \"/external:I\" .. path.join(QFE_PROJECT_ROOT, \"externals/imgui\"),\n";
		destination << "        \"/external:I\" .. path.join(QFE_PROJECT_ROOT, \"externals/assimp\"),\n";
		destination << "        \"/external:I\" .. path.join(QFE_PROJECT_ROOT, \"externals/assimp/upstream/include\"),\n";
		destination << "        \"/external:I\" .. path.join(QFE_PROJECT_ROOT, \"externals/imgui/imgui-node-editor-0.9.3\"),\n";
		destination << "    }\n";
		emitList("includedirs", &PremakeConfigurationSettings::includePaths, true);
		// Every generated project can include headers relative to the solution
		// root. Emit this at project scope too because Premake does not reliably
		// propagate workspace-level include directories to all Visual Studio
		// projects and configurations.
		destination << "    includedirs {\n";
		destination << "        path.join(QFE_PROJECT_ROOT, \".\"),\n";
		destination << "    }\n";
		emitList("defines", &PremakeConfigurationSettings::defines);
	};

	auto writeProject = [&](const ProjectNode& node) {
		std::error_code directoryError;
		std::filesystem::create_directories(node.directoryPath, directoryError);
		if (directoryError) {
			return false;
		}
		std::ofstream output(node.directoryPath / "premake.lua", std::ios::trunc);
		if (!output) {
			return false;
		}
		output << "-- Generated by QuickForgeEngine ProjectGenerator.\n";
		output << "local _sourceDirectory = path.getabsolute(path.getdirectory(_SCRIPT))\n\n";
		output << "project \"" << EscapeLuaString(projectNames.at(node.id)) << "\"\n";
		if (node.isFrameworkLayer) {
			output << "    -- QFE: framework-layer\n";
		}
		output << "    location (_sourceDirectory)\n";
		output << "    language \"C++\"\n";
		output << "    objdir (path.join(QFE_PROJECT_ROOT, \"../generated/obj/%{prj.name}/%{cfg.buildcfg}/%{cfg.platform}\"))\n";
		output << "    targetdir (path.join(QFE_PROJECT_ROOT, \"../generated/outputs/%{cfg.buildcfg}/%{cfg.platform}\"))\n";
		std::vector<std::string> sourcePatterns = SplitLines(node.sourcePatterns);
		if (sourcePatterns.empty()) {
			sourcePatterns = { "**.h", "**.hpp", "**.c", "**.cc",
				"**.cpp", "**.cxx" };
		}
		output << "    files {\n";
		for (const std::string& pattern : sourcePatterns) {
			output << "        path.join(_sourceDirectory, \""
				<< EscapeLuaString(Trim(pattern)) << "\"),\n";
		}
		output << "    }\n";
		// Executables own their Windows resources, even with custom source patterns.
		for (const char* kind : { "ConsoleApp", "WindowedApp" }) {
			output << "    filter { \"system:windows\", \"kind:" << kind << "\" }\n";
			output << "        files { path.join(_sourceDirectory, \"**.rc\") }\n";
		}
		output << "    filter {}\n";
		if (node.isFrameworkLayer) {
			const std::vector<FrameworkPlatformSources> platformSources =
				FindFrameworkPlatformSources(node.directoryPath);
			for (const FrameworkPlatformSources& platform : platformSources) {
				if (platform.sourceFiles.empty()) {
					continue;
				}
				output << "    -- Exclude " << platform.displayName
					<< " framework sources from other operating systems.\n";
				output << "    filter \"system:not " << platform.premakeSystem << "\"\n";
				output << "        removefiles {\n";
				for (const std::filesystem::path& sourceFile : platform.sourceFiles) {
					output << "            path.join(_sourceDirectory, \""
						<< EscapeLuaString(sourceFile.generic_string()) << "\"),\n";
				}
				output << "        }\n";
			}
			output << "    filter {}\n";
		}
		std::vector<std::string> nestedProjectDirectories;
		for (const ProjectNode& other : nodes_) {
			if (other.id == node.id) {
				continue;
			}
			std::error_code relativeError;
			const std::filesystem::path relative = std::filesystem::relative(
				NormalizePath(other.directoryPath), NormalizePath(node.directoryPath),
				relativeError);
			const std::string relativeString = relative.generic_string();
			if (!relativeError && !relativeString.empty() &&
				relativeString != "." && relativeString != ".." &&
				relativeString.rfind("../", 0) != 0) {
				nestedProjectDirectories.push_back(relativeString);
			}
		}
		if (!nestedProjectDirectories.empty()) {
			output << "    removefiles {\n";
			for (const std::string& directory : nestedProjectDirectories) {
				output << "        path.join(_sourceDirectory, \""
					<< EscapeLuaString(directory) << "/**\"),\n";
			}
			output << "    }\n";
		}
		// Premake does not propagate every workspace-level setting to generated
		// Visual Studio projects. Emit the effective global configuration at
		// project scope as well so build options such as /utf-8 are preserved.
		emitCommonConfigurationSettings(output);
		output << "    externalincludedirs {\n";
		output << "        path.join(QFE_PROJECT_ROOT, \"externals\"),\n";
		output << "        path.join(QFE_PROJECT_ROOT, \"externals/imgui\"),\n";
		output << "        path.join(QFE_PROJECT_ROOT, \"externals/assimp\"),\n";
		output << "        path.join(QFE_PROJECT_ROOT, \"externals/assimp/upstream/include\"),\n";
		output << "        path.join(QFE_PROJECT_ROOT, \"externals/imgui/imgui-node-editor-0.9.3\"),\n";
		output << "    }\n";
		if (node.externalLibrary) {
			// External library sources are third-party code. Keep the generated
			// target out of the project's warning budget entirely.
			output << "    warnings \"Off\"\n";
			output << "    externalwarnings \"Off\"\n";
			output << "    buildoptions { \"/WX-\" }\n";
		}

		auto sameString = [&](std::string ProjectConfigurationSettings::* member) {
			const std::string& first = node.configurationSettings.at(
				configurations.front()).*member;
			return std::all_of(configurations.begin() + 1, configurations.end(),
				[&](const std::string& configuration) {
					return node.configurationSettings.at(configuration).*member == first;
				});
		};
		auto emitStringList = [&](const char* setting,
			std::string ProjectConfigurationSettings::* member,
			bool paths = false) {
			auto valuesFor = [&](const std::string& configuration) {
				const std::string& value =
					node.configurationSettings.at(configuration).*member;
				return paths ? resolvePaths(value) : SplitLines(value);
			};
			if (sameString(member)) {
				const auto values = valuesFor(configurations.front());
				if (paths) writeExpressionList(output, setting, values);
				else writeStringList(output, setting, values);
				return;
			}
			for (const std::string& configuration : configurations) {
				beginFilter(output, configuration);
				const auto values = valuesFor(configuration);
				if (paths) writeExpressionList(output, setting, values, "        ");
				else writeStringList(output, setting, values, "        ");
			}
			endFilters(output);
		};

		std::vector<PremakeProjectKind> kinds;
		for (const std::string& configuration : configurations) {
			kinds.push_back(GetGeneratedProjectKind(node,
				node.configurationSettings.at(configuration)));
		}
		if (std::all_of(kinds.begin() + 1, kinds.end(),
			[&](PremakeProjectKind value) { return value == kinds.front(); })) {
			output << "    kind \"" << GetPremakeKindName(kinds.front()) << "\"\n";
		} else {
			for (std::size_t index = 0; index < configurations.size(); ++index) {
				beginFilter(output, configurations[index]);
				output << "        kind \"" << GetPremakeKindName(kinds[index]) << "\"\n";
			}
			endFilters(output);
		}

		emitStringList("includedirs", &ProjectConfigurationSettings::includePaths, true);
		emitStringList("defines", &ProjectConfigurationSettings::defines);
		emitStringList("buildoptions", &ProjectConfigurationSettings::buildOptions);

		std::vector<std::uint64_t> dependencyNodeIds;
		std::unordered_set<std::uint64_t> visitedDependencyIds;
		CollectDependencyClosure(node.id, dependencyNodeIds, visitedDependencyIds);
		std::vector<std::string> internalLinks;
		for (const std::uint64_t dependencyId : dependencyNodeIds) {
			const ProjectNode* dependency = FindNode(dependencyId);
			if (dependency == nullptr) {
				continue;
			}
			bool isLibrary = false;
			for (const std::string& configuration : configurations) {
				isLibrary |= IsLibraryKind(GetGeneratedProjectKind(*dependency,
					dependency->configurationSettings.at(configuration)));
			}
			if (isLibrary) {
				internalLinks.push_back(projectNames.at(dependencyId));
			}
		}
		writeStringList(output, "links", internalLinks);
		// Runtime のアセットとグラフィックスの実装は、Visual Studio が各 Framework の参照をたどって解決する。
		if (relativeToRoot(node.directoryPath) == "runtime" && projectNames.at(node.id) == "Runtime") {
			output << "    -- Visual Studio では Graphics とアセットの実装ライブラリを各 Framework 経由でリンクする。\n";
			output << "    filter \"action:vs*\"\n";
			writeStringList(output, "removelinks", { "GraphicEngine", "EngineAssetsFactory" }, "        ");
			output << "    filter {}\n";
		}

		// Non-library nodes can still produce files required by a consuming
		// project (for example a utility project which drives an external CMake
		// build). Keep those direct edges as explicit build-order dependencies.
		std::vector<std::string> buildDependencies;
		for (const ProjectLink& link : links_) {
			if (link.targetNodeId != node.id) {
				continue;
			}
			const ProjectNode* dependency = FindNode(link.sourceNodeId);
			if (dependency == nullptr) {
				continue;
			}
			bool isLibrary = false;
			for (const std::string& configuration : configurations) {
				isLibrary |= IsLibraryKind(GetGeneratedProjectKind(*dependency,
					dependency->configurationSettings.at(configuration)));
			}
			if (!isLibrary) {
				buildDependencies.push_back(projectNames.at(dependency->id));
			}
		}
		writeStringList(output, "dependson", buildDependencies);

		auto collectDependencySetting = [&](const std::string& configuration,
			std::string ProjectConfigurationSettings::* member, bool paths) {
			std::vector<std::string> values;
			std::unordered_set<std::string> seen;
			std::vector<const ProjectNode*> settingsNodes{ &node };
			for (const std::uint64_t dependencyId : dependencyNodeIds) {
				if (const ProjectNode* dependency = FindNode(dependencyId)) {
					settingsNodes.push_back(dependency);
				}
			}
			for (const ProjectNode* settingsNode : settingsNodes) {
				for (const std::string& value : SplitLines(
					settingsNode->configurationSettings.at(configuration).*member)) {
					const std::string emitted = paths ? resolvePath(value) : Trim(value);
					if (!emitted.empty() && seen.insert(emitted).second) {
						values.push_back(emitted);
					}
				}
			}
			return values;
		};
		auto emitCollectedSetting = [&](const char* setting,
			std::string ProjectConfigurationSettings::* member, bool paths) {
			std::vector<std::vector<std::string>> valuesByConfiguration;
			for (const std::string& configuration : configurations) {
				valuesByConfiguration.push_back(
					collectDependencySetting(configuration, member, paths));
			}
			const bool same = std::all_of(valuesByConfiguration.begin() + 1,
				valuesByConfiguration.end(), [&](const auto& value) {
					return value == valuesByConfiguration.front();
				});
			if (same) {
				if (paths) writeExpressionList(output, setting,
					valuesByConfiguration.front());
				else writeStringList(output, setting, valuesByConfiguration.front());
				return;
			}
			for (std::size_t index = 0; index < configurations.size(); ++index) {
				beginFilter(output, configurations[index]);
				if (paths) writeExpressionList(output, setting,
					valuesByConfiguration[index], "        ");
				else writeStringList(output, setting,
					valuesByConfiguration[index], "        ");
			}
			endFilters(output);
		};
		emitCollectedSetting("links",
			&ProjectConfigurationSettings::externalLinks, false);
		emitCollectedSetting("libdirs",
			&ProjectConfigurationSettings::libraryDirectories, true);

		auto emitCommands = [&](const char* setting,
			std::string ProjectConfigurationSettings::* member) {
			auto commandsFor = [&](const std::string& configuration) {
				std::vector<std::string> commands;
				for (const std::string& command : SplitLines(
					node.configurationSettings.at(configuration).*member)) {
					if (command == "cd Shaders && CompileShaders.cmd") {
						commands.push_back(
							"cd /d \"$(ProjectDir)Shaders\" && CompileShaders.cmd");
					} else {
						commands.push_back(command);
					}
				}
				return commands;
			};
			if (sameString(member)) {
				writeStringList(output, setting, commandsFor(configurations.front()));
				return;
			}
			for (const std::string& configuration : configurations) {
				beginFilter(output, configuration);
				writeStringList(output, setting, commandsFor(configuration), "        ");
			}
			endFilters(output);
		};
		emitCommands("prebuildcommands", &ProjectConfigurationSettings::preBuildEvent);
		emitCommands("postbuildcommands", &ProjectConfigurationSettings::postBuildEvent);
		const bool hasExecutableKind = std::any_of(kinds.begin(), kinds.end(),
			[](PremakeProjectKind kind) { return IsExecutableKind(kind); });
		if (hasExecutableKind) {
			output << "    qfeAddDxcRuntime()\n";
			// 動的ランタイムを使う構成がある場合だけ再頒布 DLL を用意する。
			const bool needsDynamicRuntime = std::any_of(configurations.begin(), configurations.end(),
				[&](const std::string& configuration) {
					return !commonPremakeSettings_.configurationSettings.at(configuration).staticRuntime;
				});
			if (needsDynamicRuntime) output << "    qfeAddPortableMsvcRuntime()\n";
		}
		output << "\n";
		output.flush();
		return static_cast<bool>(output);
	};

	for (const ProjectNode& node : nodes_) {
		if (!writeProject(node)) {
			premakeStatus_ = "Could not write premake.lua in: " +
				QFE::ConvertString(node.directoryPath.wstring());
			return;
		}
	}

	std::ofstream output(rootPath / "premake5.lua", std::ios::trunc);
	if (!output) {
		premakeStatus_ = "Could not write root premake5.lua.";
		return;
	}
	output << "-- Generated by QuickForgeEngine ProjectGenerator.\n";
	output << "local _root = path.getabsolute(path.getdirectory(_SCRIPT))\n";
	output << "QFE_PROJECT_ROOT = _root\n\n";
	// Premake omits ClCompile settings for Utility projects by default. Visual
	// Studio still needs them to parse headers with the configured C++ dialect.
	output << R"lua(if _ACTION and _ACTION:match("^vs%d+") then
    require "vstudio"
    local vc2010 = premake.vstudio.vc2010
    premake.override(vc2010.elements, "itemDefinitionGroup", function(base, cfg)
        local calls = base(cfg)
        if cfg.kind == premake.UTILITY then
            table.insert(calls, 1, vc2010.clCompile)
        end
        return calls
    end)
end

)lua";
	output << "workspace \"" << EscapeLuaString(
		Trim(commonPremakeSettings_.workspaceName).empty() ? "QuickForgeEngine" :
		Trim(commonPremakeSettings_.workspaceName)) << "\"\n";
	output << "    location (QFE_PROJECT_ROOT)\n";
	writeStringList(output, "configurations", configurations);
	output << "    objdir (path.join(QFE_PROJECT_ROOT, \"../generated/obj/%{prj.name}/%{cfg.buildcfg}/%{cfg.platform}\"))\n";
	output << "    targetdir (path.join(QFE_PROJECT_ROOT, \"../generated/outputs/%{cfg.buildcfg}/%{cfg.platform}\"))\n";

	emitCommonConfigurationSettings(output);
	// Mark bundled third-party headers as external so /Wall /WX applies to
	// engine and application code without making ImGui, stb, Assimp, and other
	// vendor headers part of the project's warning budget.
	output << "externalincludedirs {\n";
	output << "    path.join(QFE_PROJECT_ROOT, \"externals\"),\n";
	output << "    path.join(QFE_PROJECT_ROOT, \"externals/imgui\"),\n";
	output << "    path.join(QFE_PROJECT_ROOT, \"externals/assimp\"),\n";
	output << "    path.join(QFE_PROJECT_ROOT, \"externals/assimp/upstream/include\"),\n";
	output << "    path.join(QFE_PROJECT_ROOT, \"externals/imgui/imgui-node-editor-0.9.3\"),\n";
	output << "}\n";
	output << R"lua(function qfeAddStandardLibraryPch()
    filter { "kind:StaticLib or SharedLib or ConsoleApp or WindowedApp" }
        pchheader "StandardLibrary.h"
        pchsource (path.join(QFE_PROJECT_ROOT, "pch/StandardLibrary.cpp"))
        includedirs { path.join(QFE_PROJECT_ROOT, "pch") }
        files { path.join(QFE_PROJECT_ROOT, "pch/StandardLibrary.h"), path.join(QFE_PROJECT_ROOT, "pch/StandardLibrary.cpp") }
        forceincludes { "StandardLibrary.h" }
    filter { "files:**.c" }
        enablepch "Off"
        removeforceincludes { "StandardLibrary.h" }
    filter {}
end

)lua";
	output << R"lua(function qfeAddDxcRuntime()
    postbuildcommands {
        'robocopy "$(WindowsSdkDir)bin\\$(TargetPlatformVersion)\\x64" "$(TargetDir)." "dxcompiler.dll" "dxil.dll" /R:0 /W:0 /NJH /NJS /NFL /NDL /NP',
        'if not exist "$(TargetDir)dxcompiler.dll" (echo Error: dxcompiler.dll was not copied from the Windows SDK. & exit /b 1)',
        'if not exist "$(TargetDir)dxil.dll" (echo Error: dxil.dll was not copied from the Windows SDK. & exit /b 1)',
        'cmd /c exit 0',
    }
end

)lua";
	output << R"lua(function qfeAddPortableMsvcRuntime()
    filter { "system:windows", "configurations:Development or Release" }
        postbuildcommands {
            'if not exist "$(VCToolsRedistInstallDir)x64\\Microsoft.VC143.CRT\\vcruntime140.dll" (echo Error: The x64 MSVC redistributable runtime was not found. & exit /b 1)',
            'robocopy "$(VCToolsRedistInstallDir)x64\\Microsoft.VC143.CRT" "$(TargetDir)." "*.dll" /R:0 /W:0 /NJH /NJS /NFL /NDL /NP',
            'if not exist "$(TargetDir)vcruntime140.dll" (echo Error: vcruntime140.dll was not copied. & exit /b 1)',
            'if not exist "$(TargetDir)msvcp140.dll" (echo Error: msvcp140.dll was not copied. & exit /b 1)',
            'exit /b 0',
        }
    filter {}
end

)lua";
	output << "\n";

	std::unordered_set<std::uint64_t> groupedNodeIds;
	auto writeDofile = [&](const ProjectNode& node) {
		const std::string relativeDirectory = relativeToRoot(node.directoryPath);
		output << "dofile(path.join(_root, \"";
		if (relativeDirectory != ".") {
			output << EscapeLuaString(relativeDirectory) << "/";
		}
		output << "premake.lua\"))\n";
		if (relativeDirectory != "externals" &&
			relativeDirectory.rfind("externals/", 0) != 0) {
			output << "qfeAddStandardLibraryPch()\n";
		}
	};
	for (const ProjectGroup& group : groups_) {
		if (Trim(group.name).empty() || group.nodeIds.empty()) {
			continue;
		}
		output << "group \"" << EscapeLuaString(Trim(group.name)) << "\"\n";
		for (const std::uint64_t nodeId : group.nodeIds) {
			if (const ProjectNode* node = FindNode(nodeId)) {
				writeDofile(*node);
				groupedNodeIds.insert(nodeId);
			}
		}
		output << "group \"\"\n\n";
	}
	for (const ProjectNode& node : nodes_) {
		if (!groupedNodeIds.contains(node.id)) {
			writeDofile(node);
		}
	}
	output.flush();
	if (!output) {
		premakeStatus_ = "Failed while writing root premake5.lua.";
		return;
	}
	premakeStatus_ = "Generated root and per-directory Premake files: " +
		QFE::ConvertString(rootPath.wstring());
}

void QFE::APPLICATION::ProjectGenerator::SaveConfiguration(
	const ProjectGeneratorSystemCore& coreSystem)
{
	if (coreSystem.windowManager == nullptr) {
		premakeStatus_ = "Window manager is not available.";
		return;
	}
	EnsureConfigurationData();
	SynchronizeGroupMembership();
	const std::filesystem::path dataDirectory = GetProjectGeneratorDataDirectory();
	std::error_code error;
	std::filesystem::create_directories(dataDirectory, error);
	if (error) {
		premakeStatus_ = "Could not create the ProjectGenerator data directory.";
		return;
	}

	std::wstring selectedConfigurationPath;
	if (!QFE::FRAMEWORK::RequestSaveFilePathFromUser(
		*coreSystem.windowManager,
		L"ProjectGenerator Configuration (*.json)", L"*.json",
		selectedConfigurationPath,
		dataDirectory.wstring(), L"json")) {
		premakeStatus_ = "Save configuration was cancelled.";
		return;
	}
	const std::filesystem::path configurationPath =
		NormalizePath(QFE::ConvertString(selectedConfigurationPath));
	const std::filesystem::path rootPath = NormalizePath(
		QFE::ConvertString(directoryManager_.GetLootDirectory()));
	const std::filesystem::path relativeRoot =
		rootPath.lexically_relative(configurationPath.parent_path());

	nlohmann::json configuration = nlohmann::json::object();
	configuration["version"] = 7;
	configuration["rootDirectory"] = QFE::ConvertString(
		(relativeRoot.empty() ? rootPath : relativeRoot).generic_wstring());
	configuration["nextNodeId"] = nextNodeId_;
	configuration["nextLinkId"] = nextLinkId_;
	configuration["nextGroupId"] = nextGroupId_;
	configuration["commonPremakeSettings"] = {
		{ "workspaceName", commonPremakeSettings_.workspaceName },
		{ "architecture", commonPremakeSettings_.architecture },
		{ "configurations", commonPremakeSettings_.configurations },
		{ "cppDialect", commonPremakeSettings_.cppDialect },
		{ "staticRuntime", commonPremakeSettings_.staticRuntime },
		{ "flags", commonPremakeSettings_.flags },
		{ "buildOptions", commonPremakeSettings_.buildOptions },
		{ "debugDirectory", commonPremakeSettings_.debugDirectory },
		{ "includePaths", commonPremakeSettings_.includePaths },
		{ "defines", commonPremakeSettings_.defines },
	};
	nlohmann::json& commonPremakeSettingsJson = configuration.at("commonPremakeSettings");
	commonPremakeSettingsJson.emplace("configurationSettings", nlohmann::json::object());
	nlohmann::json& commonConfigurationSettings = commonPremakeSettingsJson.at("configurationSettings");
	for (const std::string& configurationName :
		SplitLines(commonPremakeSettings_.configurations)) {
		const PremakeConfigurationSettings& settings =
			commonPremakeSettings_.configurationSettings.at(configurationName);
		commonConfigurationSettings.emplace(configurationName, nlohmann::json{
				{ "architecture", settings.architecture },
				{ "cppDialect", settings.cppDialect },
				{ "staticRuntime", settings.staticRuntime },
				{ "flags", settings.flags },
				{ "buildOptions", settings.buildOptions },
				{ "debugDirectory", settings.debugDirectory },
				{ "includePaths", settings.includePaths },
				{ "defines", settings.defines },
				{ "runtime", settings.runtime },
				{ "optimize", settings.optimize },
				{ "symbols", settings.symbols },
			});
	}
	configuration["nodes"] = nlohmann::json::array();
	for (const ProjectNode& node : nodes_) {
		const ImVec2 editorPosition = nodeEditorFramework_.GetNodePosition(
			ToEditorNodeId(node.id));
		const ImVec2 currentPosition =
			(editorPosition.x == FLT_MAX || editorPosition.y == FLT_MAX)
			? node.initialPosition : editorPosition;
		nlohmann::json nodeJson = nlohmann::json::object();
		nodeJson["id"] = node.id;
		nodeJson["name"] = node.name;
		nodeJson["projectName"] = node.projectName;
		nodeJson["sourcePatterns"] = node.sourcePatterns;
		nodeJson["isFrameworkLayer"] = node.isFrameworkLayer;
		const std::filesystem::path relativeNode =
			NormalizePath(node.directoryPath).lexically_relative(rootPath);
		nodeJson["directoryPath"] = QFE::ConvertString(
			(relativeNode.empty() ? node.directoryPath : relativeNode).generic_wstring());
		nodeJson["kind"] = static_cast<int>(node.kind);
		nodeJson["externalLibrary"] = node.externalLibrary;
		nodeJson["includePaths"] = node.includePaths;
		nodeJson["preBuildEvent"] = node.preBuildEvent;
		nodeJson["postBuildEvent"] = node.postBuildEvent;
		nodeJson["externalLinks"] = nlohmann::json::array();
		for (const ProjectNode::ExternalLink& externalLink : node.externalLinks) {
			nodeJson["externalLinks"].push_back({
				{ "filter", externalLink.filter },
				{ "name", externalLink.name },
			});
		}
		nodeJson["libraryDirectories"] = nlohmann::json::array();
		for (const ProjectNode::LibraryDirectory& libraryDirectory :
			node.libraryDirectories) {
			nodeJson["libraryDirectories"].push_back({
				{ "filter", libraryDirectory.filter },
				{ "path", libraryDirectory.path },
			});
		}
		nodeJson["configurationSettings"] = nlohmann::json::object();
		nlohmann::json& nodeConfigurationSettings = nodeJson.at("configurationSettings");
		for (const std::string& configurationName :
			SplitLines(commonPremakeSettings_.configurations)) {
			const ProjectConfigurationSettings& settings =
				node.configurationSettings.at(configurationName);
			nodeConfigurationSettings.emplace(configurationName, nlohmann::json{
				{ "kind", static_cast<int>(settings.kind) },
				{ "includePaths", settings.includePaths },
				{ "defines", settings.defines },
				{ "buildOptions", settings.buildOptions },
				{ "preBuildEvent", settings.preBuildEvent },
				{ "postBuildEvent", settings.postBuildEvent },
				{ "externalLinks", settings.externalLinks },
				{ "libraryDirectories", settings.libraryDirectories },
			});
		}
		nodeJson["position"] = {
			{ "x", currentPosition.x },
			{ "y", currentPosition.y },
		};
		configuration["nodes"].push_back(std::move(nodeJson));
	}
	configuration["groups"] = nlohmann::json::array();
	for (const ProjectGroup& group : groups_) {
		nlohmann::json groupJson = nlohmann::json::object();
		groupJson["id"] = group.id;
		groupJson["name"] = group.name;
		groupJson["nodeIds"] = group.nodeIds;
		groupJson["position"] = {
			{ "x", group.initialPosition.x },
			{ "y", group.initialPosition.y },
		};
		groupJson["size"] = {
			{ "x", group.size.x },
			{ "y", group.size.y },
		};
		configuration["groups"].push_back(std::move(groupJson));
	}
	configuration["links"] = nlohmann::json::array();
	for (const ProjectLink& link : links_) {
		const char* dependencyMode =
			link.dependencyMode == ProjectLinkDependencyMode::Transitive
			? "transitive"
			: "direct";
		configuration["links"].push_back({
			{ "id", link.id },
			{ "sourceNodeId", link.sourceNodeId },
			{ "targetNodeId", link.targetNodeId },
			{ "dependencyMode", dependencyMode },
		});
	}

	const std::string configurationPathString =
		QFE::ConvertString(configurationPath.wstring());
	if (!QFE::FILE::SaveJSONToFile(configurationPathString, configuration)) {
		premakeStatus_ = "Could not save ProjectGenerator configuration.";
		return;
	}
	premakeStatus_ = "Saved configuration: " + configurationPathString;
}

void QFE::APPLICATION::ProjectGenerator::LoadConfiguration(
	const ProjectGeneratorSystemCore& coreSystem)
{
	if (coreSystem.windowManager == nullptr) {
		premakeStatus_ = "Window manager is not available.";
		return;
	}
	const std::filesystem::path dataDirectory =
		GetProjectGeneratorDataDirectory();
	std::error_code directoryError;
	std::filesystem::create_directories(dataDirectory, directoryError);
	if (directoryError) {
		premakeStatus_ =
			"Could not access the ProjectGenerator data directory.";
		return;
	}

	std::wstring selectedConfigurationPath;
	if (!QFE::FRAMEWORK::RequestGetFilePathFromUser(
		*coreSystem.windowManager,
		L"ProjectGenerator Configuration (*.json)", L"*.json",
		selectedConfigurationPath,
		dataDirectory.wstring())) {
		premakeStatus_ = "Load configuration was cancelled.";
		return;
	}
	LoadConfiguration(QFE::ConvertString(selectedConfigurationPath));
}

void QFE::APPLICATION::ProjectGenerator::LoadConfiguration(
	const std::filesystem::path& configurationPath)
{
	std::filesystem::path resolvedConfigurationPath = configurationPath;
	resolvedConfigurationPath = NormalizePath(resolvedConfigurationPath);
	std::ifstream input(resolvedConfigurationPath);
	if (!input) {
		premakeStatus_ = "ProjectGenerator configuration was not found.";
		return;
	}

	nlohmann::json configuration;
	try {
		input >> configuration;
	} catch (const nlohmann::json::exception&) {
		premakeStatus_ = "ProjectGenerator configuration contains invalid JSON.";
		return;
	}
	if (!configuration.is_object() ||
		!configuration.contains("nodes") || !configuration["nodes"].is_array()) {
		premakeStatus_ = "ProjectGenerator configuration has an invalid format.";
		return;
	}
	commonPremakeSettings_ = PremakeCommonSettings{};
	if (configuration.contains("commonPremakeSettings")) {
		if (!configuration["commonPremakeSettings"].is_object()) {
			premakeStatus_ =
				"ProjectGenerator common Premake settings have an invalid format.";
			return;
		}
		try {
			const nlohmann::json& commonSettings =
				configuration["commonPremakeSettings"];
			commonPremakeSettings_.workspaceName = commonSettings.value(
				"workspaceName", commonPremakeSettings_.workspaceName);
			commonPremakeSettings_.architecture = commonSettings.value(
				"architecture", commonPremakeSettings_.architecture);
			commonPremakeSettings_.configurations = commonSettings.value(
				"configurations", commonPremakeSettings_.configurations);
			commonPremakeSettings_.cppDialect = commonSettings.value(
				"cppDialect", commonPremakeSettings_.cppDialect);
			commonPremakeSettings_.staticRuntime = commonSettings.value(
				"staticRuntime", commonPremakeSettings_.staticRuntime);
			commonPremakeSettings_.flags = commonSettings.value(
				"flags", commonPremakeSettings_.flags);
			commonPremakeSettings_.buildOptions = commonSettings.value(
				"buildOptions", commonPremakeSettings_.buildOptions);
			commonPremakeSettings_.debugDirectory = commonSettings.value(
				"debugDirectory", commonPremakeSettings_.debugDirectory);
			commonPremakeSettings_.includePaths = commonSettings.value(
				"includePaths", commonPremakeSettings_.includePaths);
			commonPremakeSettings_.defines = commonSettings.value(
				"defines", commonPremakeSettings_.defines);
			commonPremakeSettings_.configurationSettings.clear();
			if (commonSettings.contains("configurationSettings") &&
				commonSettings["configurationSettings"].is_object()) {
				for (auto iterator =
					commonSettings["configurationSettings"].begin();
					iterator != commonSettings["configurationSettings"].end();
					++iterator) {
					const nlohmann::json& value = iterator.value();
					if (!value.is_object()) {
						continue;
					}
					PremakeConfigurationSettings settings =
						MakeDefaultCommonConfiguration(iterator.key(),
							commonPremakeSettings_);
					settings.architecture = value.value("architecture", settings.architecture);
					settings.cppDialect = value.value("cppDialect", settings.cppDialect);
					settings.staticRuntime = value.value("staticRuntime", settings.staticRuntime);
					settings.flags = value.value("flags", settings.flags);
					settings.buildOptions = value.value("buildOptions", settings.buildOptions);
					settings.debugDirectory = value.value("debugDirectory", settings.debugDirectory);
					settings.includePaths = value.value("includePaths", settings.includePaths);
					settings.defines = value.value("defines", settings.defines);
					settings.runtime = value.value("runtime", settings.runtime);
					settings.optimize = value.value("optimize", settings.optimize);
					settings.symbols = value.value("symbols", settings.symbols);
					commonPremakeSettings_.configurationSettings.emplace(
						iterator.key(), std::move(settings));
				}
			}
		} catch (const nlohmann::json::exception&) {
			premakeStatus_ =
				"ProjectGenerator common Premake settings contain invalid values.";
			return;
		}
	}

	std::string rootLoadStatus;
	const std::string rootDirectory = configuration.value("rootDirectory", "");
	std::filesystem::path loadedRootPath;
	if (!rootDirectory.empty()) {
		loadedRootPath = QFE::ConvertString(rootDirectory);
		if (!loadedRootPath.is_absolute()) {
			loadedRootPath = resolvedConfigurationPath.parent_path() /
				loadedRootPath;
		}
		loadedRootPath = NormalizePath(loadedRootPath);
		std::error_code error;
		if (!std::filesystem::is_directory(loadedRootPath, error)) {
			rootLoadStatus = " Saved root directory was not found.";
		} else if (!directoryManager_.SetLootDirectory(
			QFE::ConvertString(loadedRootPath.wstring()))) {
			rootLoadStatus = " Could not start the saved root directory scan.";
		}
	}

	nodes_.clear();
	links_.clear();
	groups_.clear();
	nextNodeId_ = configuration.value("nextNodeId", std::uint64_t(1));
	nextLinkId_ = configuration.value("nextLinkId", std::uint64_t(1));
	nextGroupId_ = configuration.value("nextGroupId", std::uint64_t(1));
	if (nextNodeId_ == 0) {
		nextNodeId_ = 1;
	}
	if (nextLinkId_ == 0) {
		nextLinkId_ = 1;
	}
	if (nextGroupId_ == 0) {
		nextGroupId_ = 1;
	}
	selectedNodeId_ = 0;
	selectedGroupId_ = 0;
	nodeSettingsOpen_ = false;
	groupSettingsOpen_ = false;

	std::unordered_set<std::uint64_t> loadedNodeIds;
	std::size_t invalidNodeCount = 0;
	for (const nlohmann::json& nodeJson : configuration["nodes"]) {
		try {
			const std::uint64_t nodeId = nodeJson.value("id", std::uint64_t(0));
			const std::string directoryPath = nodeJson.value("directoryPath", "");
			if (nodeId == 0 || directoryPath.empty() ||
				!loadedNodeIds.insert(nodeId).second) {
				++invalidNodeCount;
				continue;
			}

			ProjectNode node;
			node.id = nodeId;
			node.name = nodeJson.value("name", "");
			node.projectName = nodeJson.value("projectName", node.name);
			node.sourcePatterns = nodeJson.value("sourcePatterns", "");
			node.isFrameworkLayer = nodeJson.value("isFrameworkLayer", false);
			if (node.name.empty()) {
				node.name = QFE::ConvertString(
					std::filesystem::path(QFE::ConvertString(directoryPath)).filename().wstring());
			}
			if (node.projectName.empty()) {
				node.projectName = node.name;
			}
			node.directoryPath = QFE::ConvertString(directoryPath);
			if (!node.directoryPath.is_absolute() && !loadedRootPath.empty()) {
				node.directoryPath = loadedRootPath / node.directoryPath;
			}
			node.directoryPath = NormalizePath(node.directoryPath);
			const int kind = nodeJson.value("kind", 0);
			if (kind >= 0 && kind < IM_ARRAYSIZE(kPremakeProjectKinds)) {
				node.kind = static_cast<PremakeProjectKind>(kind);
			}
			node.includePaths = nodeJson.value("includePaths", "");
			node.externalLibrary = nodeJson.value("externalLibrary", false);
			node.preBuildEvent = nodeJson.value("preBuildEvent", "");
			node.postBuildEvent = nodeJson.value("postBuildEvent", "");
			if (nodeJson.contains("configurationSettings") &&
				nodeJson["configurationSettings"].is_object()) {
				for (auto iterator = nodeJson["configurationSettings"].begin();
					iterator != nodeJson["configurationSettings"].end(); ++iterator) {
					const nlohmann::json& value = iterator.value();
					if (!value.is_object()) {
						continue;
					}
					ProjectConfigurationSettings settings;
					const int configurationKind = value.value("kind", 0);
					if (configurationKind >= 0 &&
						configurationKind < IM_ARRAYSIZE(kPremakeProjectKinds)) {
						settings.kind = static_cast<PremakeProjectKind>(configurationKind);
					}
					settings.includePaths = value.value("includePaths", "");
					settings.defines = value.value("defines", "");
					settings.buildOptions = value.value("buildOptions", "");
					settings.preBuildEvent = value.value("preBuildEvent", "");
					settings.postBuildEvent = value.value("postBuildEvent", "");
					settings.externalLinks = value.value("externalLinks", "");
					settings.libraryDirectories = value.value("libraryDirectories", "");
					node.configurationSettings.emplace(iterator.key(),
						std::move(settings));
				}
			}
			if (nodeJson.contains("externalLinks") &&
				nodeJson["externalLinks"].is_array()) {
				for (const nlohmann::json& externalLinkJson :
					nodeJson["externalLinks"]) {
					const std::string name = externalLinkJson.value("name", "");
					if (!name.empty()) {
						node.externalLinks.push_back({
							externalLinkJson.value("filter", ""), name });
					}
				}
			}
			if (nodeJson.contains("libraryDirectories") &&
				nodeJson["libraryDirectories"].is_array()) {
				for (const nlohmann::json& directoryJson :
					nodeJson["libraryDirectories"]) {
					const std::string path = directoryJson.value("path", "");
					if (!path.empty()) {
						node.libraryDirectories.push_back({
							directoryJson.value("filter", ""), path });
					}
				}
			}
			if (nodeJson.contains("position") && nodeJson["position"].is_object()) {
				const nlohmann::json& position = nodeJson["position"];
				node.initialPosition.x = position.value("x", 0.0f);
				node.initialPosition.y = position.value("y", 0.0f);
			}
			// The editor node is created at the next BeginNode; apply its saved
			// position there.
			node.positionInitialized = false;
			RefreshFrameworkOperatingSystems(node);
			nodes_.push_back(std::move(node));

			if (nodeId < std::numeric_limits<std::uint64_t>::max() &&
				nextNodeId_ <= nodeId) {
				nextNodeId_ = nodeId + 1;
			}
		} catch (const nlohmann::json::exception&) {
			++invalidNodeCount;
		}
	}
	EnsureConfigurationData();

	std::unordered_set<std::uint64_t> knownNodeIds;
	for (const ProjectNode& node : nodes_) {
		knownNodeIds.insert(node.id);
	}

	std::unordered_set<std::uint64_t> loadedGroupIds;
	std::unordered_set<std::uint64_t> groupedNodeIds;
	std::size_t invalidGroupCount = 0;
	if (configuration.contains("groups") && configuration["groups"].is_array()) {
		for (const nlohmann::json& groupJson : configuration["groups"]) {
			try {
				ProjectGroup group;
				group.id = groupJson.value("id", std::uint64_t(0));
				group.name = groupJson.value("name", "");
				if (group.id == 0 || !loadedGroupIds.insert(group.id).second) {
					++invalidGroupCount;
					continue;
				}

				if (groupJson.contains("nodeIds") &&
					groupJson["nodeIds"].is_array()) {
					for (const nlohmann::json& nodeIdJson : groupJson["nodeIds"]) {
						const std::uint64_t nodeId = nodeIdJson.get<std::uint64_t>();
						if (knownNodeIds.contains(nodeId) &&
							groupedNodeIds.insert(nodeId).second) {
							group.nodeIds.push_back(nodeId);
						}
					}
				}

				if (groupJson.contains("position") &&
					groupJson["position"].is_object()) {
					const nlohmann::json& position = groupJson["position"];
					group.initialPosition.x = position.value("x", 0.0f);
					group.initialPosition.y = position.value("y", 0.0f);
				}
				if (groupJson.contains("size") &&
					groupJson["size"].is_object()) {
					const nlohmann::json& size = groupJson["size"];
					group.size.x = std::max(size.value("x", group.size.x), 80.0f);
					group.size.y = std::max(size.value("y", group.size.y), 80.0f);
				}
				group.positionInitialized = false;
				group.needsBoundsUpdate = false;
				const std::uint64_t loadedGroupId = group.id;
				groups_.push_back(std::move(group));

				if (loadedGroupId < std::numeric_limits<std::uint64_t>::max() &&
					nextGroupId_ <= loadedGroupId) {
					nextGroupId_ = loadedGroupId + 1;
				}
			} catch (const nlohmann::json::exception&) {
				++invalidGroupCount;
			}
		}
	}
	std::size_t invalidLinkCount = 0;
	if (configuration.contains("links") && configuration["links"].is_array()) {
		for (const nlohmann::json& linkJson : configuration["links"]) {
			try {
				ProjectLink link;
				link.id = linkJson.value("id", std::uint64_t(0));
				link.sourceNodeId = linkJson.value("sourceNodeId", std::uint64_t(0));
				link.targetNodeId = linkJson.value("targetNodeId", std::uint64_t(0));
				if (linkJson.contains("dependencyMode") &&
					linkJson["dependencyMode"].is_string()) {
					const std::string mode =
						linkJson["dependencyMode"].get<std::string>();
					if (mode == "direct") {
						link.dependencyMode =
							ProjectLinkDependencyMode::DirectOnly;
					} else if (mode == "visual") {
						// The former visual-only mode is now a direct dependency.
						link.dependencyMode =
							ProjectLinkDependencyMode::DirectOnly;
					} else {
						link.dependencyMode =
							ProjectLinkDependencyMode::Transitive;
					}
				} else {
					// Configurations saved before dependencyMode was introduced
					// used false for a visual-only relationship. Visual-only links
					// are now migrated to direct-only dependencies.
					link.dependencyMode = linkJson.value("dependency", true)
						? ProjectLinkDependencyMode::Transitive
						: ProjectLinkDependencyMode::DirectOnly;
				}
				if (link.id == 0 || !knownNodeIds.contains(link.sourceNodeId) ||
					!knownNodeIds.contains(link.targetNodeId) ||
					LinkExists(link.sourceNodeId, link.targetNodeId)) {
					++invalidLinkCount;
					continue;
				}
				links_.push_back(link);
				if (link.id < std::numeric_limits<std::uint64_t>::max() &&
					nextLinkId_ <= link.id) {
					nextLinkId_ = link.id + 1;
				}
			} catch (const nlohmann::json::exception&) {
				++invalidLinkCount;
			}
		}
	}
	SimplifyDependencyLinks();

	if (nodeEditorFramework_.IsInitialized()) {
		nodeEditorFramework_.ClearSelection();
		for (const ProjectNode& node : nodes_) {
			nodeEditorFramework_.SetNodePosition(
				ToEditorNodeId(node.id), node.initialPosition);
		}
		for (const ProjectGroup& group : groups_) {
			const QFE::FRAMEWORK::NodeEditorFramework::NodeId editorGroupId =
				ToEditorGroupId(group.id);
			nodeEditorFramework_.SetNodePosition(
				editorGroupId, group.initialPosition);
			nodeEditorFramework_.SetGroupSize(editorGroupId, group.size);
		}
	}

	const std::string configurationPathString =
		QFE::ConvertString(resolvedConfigurationPath.wstring());
	std::ostringstream status;
	status << "Loaded configuration: " << configurationPathString << " ("
		<< nodes_.size() << " node(s), " << links_.size() << " link(s), "
		<< groups_.size() << " group(s)).";
	if (invalidNodeCount != 0 || invalidLinkCount != 0 || invalidGroupCount != 0) {
		status << " Skipped " << invalidNodeCount << " node(s) and "
			<< invalidLinkCount << " link(s), " << invalidGroupCount
			<< " group(s).";
	}
	status << rootLoadStatus;
	premakeStatus_ = status.str();
}

bool QFE::APPLICATION::ProjectGenerator::GenerateFromConfiguration(
	const std::filesystem::path& configurationPath)
{
	LoadConfiguration(configurationPath);
	if (premakeStatus_.rfind("Loaded configuration:", 0) != 0) {
		return false;
	}
	GenerateCentralPremake();
	return premakeStatus_.rfind(
		"Generated root and per-directory Premake files:", 0) == 0;
}

void QFE::APPLICATION::ProjectGenerator::ArrangeNodesLeftToRight()
{
	if (!nodeEditorFramework_.IsInitialized()) {
		return;
	}

	std::unordered_map<std::uint64_t, std::uint32_t> levels;
	for (const ProjectNode& node : nodes_) {
		levels[node.id] = 0;
	}

	// A valid graph is acyclic, so repeated relaxation produces a
	// left-to-right topological layout.
	for (std::size_t pass = 0; pass < nodes_.size(); ++pass) {
		for (const ProjectLink& link : links_) {
			levels[link.targetNodeId] = std::max(
				levels[link.targetNodeId], levels[link.sourceNodeId] + 1);
		}
	}

	std::unordered_map<std::uint64_t, std::size_t> dependencyCounts;
	for (const ProjectNode& node : nodes_) {
		std::vector<std::uint64_t> dependencies;
		std::unordered_set<std::uint64_t> visited;
		CollectDependencyClosure(node.id, dependencies, visited);
		dependencyCounts[node.id] = dependencies.size();
	}

	std::vector<ProjectNode*> orderedNodes;
	orderedNodes.reserve(nodes_.size());
	for (ProjectNode& node : nodes_) {
		orderedNodes.push_back(&node);
	}
	std::sort(orderedNodes.begin(), orderedNodes.end(),
		[&levels, &dependencyCounts](const ProjectNode* left,
			const ProjectNode* right) {
			if (levels[left->id] != levels[right->id]) {
				return levels[left->id] < levels[right->id];
			}
			if (dependencyCounts[left->id] != dependencyCounts[right->id]) {
				return dependencyCounts[left->id] < dependencyCounts[right->id];
			}
			return ToLowerAscii(left->projectName) <
				ToLowerAscii(right->projectName);
		});

	std::unordered_map<std::uint32_t, std::unordered_set<std::uint32_t>>
		usedRowsByLevel;
	std::unordered_map<std::uint64_t, std::uint32_t> rowByNodeId;
	for (ProjectNode* node : orderedNodes) {
		const std::uint32_t level = levels[node->id];
		std::uint64_t dependencyRowTotal = 0;
		std::uint32_t positionedDependencyCount = 0;
		for (const ProjectLink& link : links_) {
			if (link.targetNodeId != node->id) {
				continue;
			}
			const auto dependencyRow = rowByNodeId.find(link.sourceNodeId);
			if (dependencyRow != rowByNodeId.end()) {
				dependencyRowTotal += dependencyRow->second;
				++positionedDependencyCount;
			}
		}
		std::uint32_t row = positionedDependencyCount == 0
			? 0
			: static_cast<std::uint32_t>(
				dependencyRowTotal / positionedDependencyCount);
		auto& usedRows = usedRowsByLevel[level];
		while (usedRows.contains(row)) {
			++row;
		}
		usedRows.insert(row);
		rowByNodeId[node->id] = row;
		node->initialPosition = ImVec2(
			static_cast<float>(level) * 260.0f,
			static_cast<float>(row) * 180.0f);
		node->positionInitialized = true;
		nodeEditorFramework_.SetNodePosition(
			ToEditorNodeId(node->id), node->initialPosition);
	}
}

const char* QFE::APPLICATION::ProjectGenerator::GetPremakeKindName(
	PremakeProjectKind kind)
{
	const int index = static_cast<int>(kind);
	if (index < 0 || index >= IM_ARRAYSIZE(kPremakeProjectKinds)) {
		return kPremakeProjectKinds[0];
	}
	return kPremakeProjectKinds[index];
}

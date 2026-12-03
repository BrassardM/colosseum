#pragma once


#include <cstddef>
#include <cstdint>

#include <array>
#include <ctime>
//#include <format>
#include <iostream>
#include <iomanip>
#include <memory>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <chrono>
#include <unordered_map>
#include <thread>

#ifdef _WIN32
	#include <Windows.h>
	#undef near
	#undef far
#endif

#include <glbinding/Binding.h>
#include <glbinding/gl/gl.h>
#include <SFML/Window.hpp>
#include <SFML/Graphics.hpp>

#include <imgui/imgui.h>
#include <imgui/imgui_impl_opengl3.h>

#include <ext/sfml_utils.hpp>
#include <ext/utils.hpp>


using namespace gl;


struct WindowSettings
{
	sf::VideoMode videoMode = sf::VideoMode({600, 600});
	int fps = 30;
	sf::ContextSettings context = sf::ContextSettings(24, 8);
};

class OpenGLApplication
{
public:
	virtual ~OpenGLApplication() = default;

	void run(int& argc, char* argv[], std::string_view title = "OpenGL Application", const WindowSettings& settings = {}) {
		argc_ = argc;
		argv_ = argv;

		settings_ = settings;

		createWindowAndContext(title);
		printGLInfo();
		std::cout << std::endl;

		init();

		startTime_ = std::chrono::system_clock::now();
		lastFrameTime_ = std::chrono::high_resolution_clock::now();
		deltaTime_ = 1.0f / settings_.fps;

		currentMouseState_ = lastMouseState_ = getMouseState(window_);

		frame_ = 0;

		printKeybinds();
		
		handleEvents();
		updateDeltaTime();
		ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();

		while (window_.isOpen()) {			
			drawFrame();
			
			ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

			window_.display();
            
            handleEvents();
			updateDeltaTime();
			ImGui_ImplOpenGL3_NewFrame();
            ImGui::NewFrame();

			frame_++;
		}
		
		ImGui_ImplOpenGL3_Shutdown();
        ImGui::DestroyContext();
	}

	const sf::Window& getWindow() const { return window_; }

	const MouseState& getMouse() const {
		return currentMouseState_;
	}

	int getCurrentFrameNumber() const {
		return frame_;
	}

	float getFrameDeltaTime() const {
		return deltaTime_;
	}

	float getWindowAspect() const {
		auto windowSize = window_.getSize();
		float aspect = (float)windowSize.x / windowSize.y;
		return aspect;
	}

	auto getStartTime() const {
		return startTime_;
	}

	std::string formatStartTime(const std::string& format = "%Y-%m-%d %H:%M:%S") const {
		std::time_t timestamp = std::chrono::system_clock::to_time_t(startTime_);
		auto locTime = localtime(&timestamp);
		return (std::stringstream() << std::put_time(locTime, format.c_str())).str();
	}

	void printKeybinds() const {
		if (not keybindMessage_.empty())
			std::cout << "\n" << "Keybinds" << "\n"
			          << keybindMessage_ << "\n" << std::endl;
	}

	void setKeybindMessage(std::string_view msg) {
		keybindMessage_ = trim(msg);
		if (not keybindMessage_.empty())
			keybindMessage_ = "    " + replaceAll(trim(msg), "\n", "\n    ");
	}

	void printGLInfo() {
		auto openglVersion = glGetString(GL_VERSION);
		auto openglVendor = glGetString(GL_VENDOR);
		auto openglRenderer = glGetString(GL_RENDERER);
		auto glslVersion = glGetString(GL_SHADING_LANGUAGE_VERSION);
		auto& sfmlSettings = window_.getSettings();
		printf("OpenGL         %s\n", openglVersion);
		printf("GPU            %s, %s\n", openglRenderer, openglVendor);
		printf("GLSL           %s\n", glslVersion);
		printf("SFML Context   %i.%i\n", sfmlSettings.majorVersion, sfmlSettings.minorVersion);
		printf("Depth bits     %i\n", sfmlSettings.depthBits);
		printf("Stencil bits   %i\n", sfmlSettings.stencilBits);
	}

	sf::Image captureCurrentFrame(GLenum buffer = GL_FRONT) {
		auto windowSize = window_.getSize();
		size_t numPixels = windowSize.x * windowSize.y;

		GLint readBufferSrc;
		glGetIntegerv(GL_READ_BUFFER, &readBufferSrc);
		glReadBuffer(buffer);
		std::vector<uint8_t> pixels(numPixels * sizeof(sf::Color), 0);
		glReadPixels(0, 0, windowSize.x, windowSize.y, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
		glReadBuffer((GLenum)readBufferSrc);
		sf::Image img;
		img.resize({windowSize.x, windowSize.y}, pixels.data());
		img.flipVertically();

		return img;
	}

	std::string saveScreenshot(const std::string& folder = "screenshots", const std::string& filename = "") {
		using namespace std::filesystem;

		path trimmedFilename = trim(filename);
		path trimmedFolder = trim(folder);

		sf::Image frameImage = captureCurrentFrame();

		if (not trimmedFolder.empty())
			create_directory(trimmedFolder);

		std::string filePathStr;
		if (not trimmedFilename.empty()) {
			filePathStr = (trimmedFolder / trimmedFilename).make_preferred().string();
		} else {
			int frameNumber = getCurrentFrameNumber();
			std::string dateTimeStr = formatStartTime("%Y%m%d_%H%M%S");
			std::string execFilename = argv_[0];
			path execName = path(execFilename).stem();
			std::stringstream ss;
			std::string outputName = (trimmedFolder / execName).make_preferred().string();
			ss << outputName << "_" << dateTimeStr << "_" << frameNumber;
			filePathStr = ss.str();
		}

		std::thread savingThread([=]() {
			bool ok = frameImage.saveToFile(filePathStr);
			if (not ok)
			    std::cerr << "Could not write image to disk" << "\n";
		});
		savingThread.detach();

		return filePathStr;
	}


	virtual void init() { }

	virtual void drawFrame() { }

	virtual void onClose() { }

	virtual void onKeyPress(const sf::Event::KeyPressed& key) { }

	virtual void onKeyRelease(const sf::Event::KeyReleased& key) { }

	virtual void onMouseButtonPress(const sf::Event::MouseButtonPressed& mouseBtn) { }

	virtual void onMouseButtonRelease(const sf::Event::MouseButtonReleased& mouseBtn) { }

	virtual void onMouseMove(const sf::Event::MouseMoved& mouseDelta) { }

	virtual void onMouseScroll(const sf::Event::MouseWheelScrolled& mouseScroll) { }

	virtual void onResize(const sf::Event::Resized& event) { }

	virtual void onEvent(const sf::Event& event) { }

protected:
	void handleEvents() {
		lastMouseState_ = currentMouseState_;
		currentMouseState_ = getMouseState(window_);
		ImGuiIO& io = ImGui::GetIO();

		while (auto event = window_.pollEvent()) {
			onEvent(*event);

			if (event->is<sf::Event::Closed>()) {
				glFinish();
				onClose();
				glFinish();
				window_.close();
			} else if (auto* e = event->getIf<sf::Event::Resized>()) {
				glViewport(0, 0, e->size.x, e->size.y);
                io.DisplaySize.x = e->size.x;
                io.DisplaySize.y = e->size.y;
				onResize(*e);
				lastResize_ = *e;
			} else if (auto* e = event->getIf<sf::Event::KeyPressed>()) {
				onKeyPress(*e);
			} else if (auto* e = event->getIf<sf::Event::KeyReleased>()) {
				onKeyRelease(*e);
			} else if (auto* e = event->getIf<sf::Event::MouseButtonPressed>()) {
			    io.AddMouseButtonEvent((int)e->button, true);
				onMouseButtonPress(*e);
			} else if (auto* e = event->getIf<sf::Event::MouseButtonReleased>()) {
			    io.AddMouseButtonEvent((int)e->button, false);
				onMouseButtonRelease(*e);
			} else if (auto* e = event->getIf<sf::Event::MouseMoved>()) {
			    io.AddMousePosEvent(e->position.x, e->position.y);
				onMouseMove({{
					e->position.x - lastMouseState_.relative.x,
					e->position.y - lastMouseState_.relative.y
				}});
			} else if (auto* e = event->getIf<sf::Event::MouseWheelScrolled>()) {
			    if (e->wheel == sf::Mouse::Wheel::Vertical)
    				io.AddMouseWheelEvent(0, e->delta);
				else
				    io.AddMouseWheelEvent(e->delta, 0);
				onMouseScroll(*e);
			}
		}
	}

	void createWindowAndContext(std::string_view title) {
		#ifdef _WIN32
			SetConsoleOutputCP(65001);
			SetConsoleCP(65001);
		#endif

		window_.create(
			settings_.videoMode,
			sfStr(title),
			sf::Style::Default,
			sf::State::Windowed,
			settings_.context
		);
		window_.setFramerateLimit(settings_.fps);
		bool ok = window_.setActive(true);
		if (not ok)
			std::cerr << "Could not activate created window" << "\n";
		lastResize_ = {{window_.getSize().x, window_.getSize().y}};

		glbinding::Binding::initialize(nullptr);
		ImGui::CreateContext();
        ImGui_ImplOpenGL3_Init();
		ImGui::GetIO().DisplaySize.x = window_.getSize().x;
		ImGui::GetIO().DisplaySize.y = window_.getSize().y;
	}

	void updateDeltaTime() {
		using namespace std::chrono;
		auto t = high_resolution_clock::now();
		duration<float> dt = t - lastFrameTime_;
		deltaTime_ = dt.count();
		lastFrameTime_ = t;
		ImGui::GetIO().DeltaTime = deltaTime_;
	}

	sf::RenderWindow window_;
	sf::Event::Resized lastResize_ = {};
	int frame_ = 0;
	float deltaTime_ = 0.0f;
	std::chrono::system_clock::time_point startTime_;
	std::chrono::high_resolution_clock::time_point lastFrameTime_;
	MouseState lastMouseState_ = {};
	MouseState currentMouseState_ = {};

	int argc_ = 0;
	char** argv_ = nullptr;
	WindowSettings settings_;
	std::string keybindMessage_;
};


inline void printGLError(std::string_view sourceFile = "", int sourceLine = -1) {
	static const std::unordered_map<GLenum, std::string> codeToName = {
		{GL_NO_ERROR, "GL_NO_ERROR"},
		{GL_INVALID_ENUM, "GL_INVALID_ENUM"},
		{GL_INVALID_VALUE, "GL_INVALID_VALUE"},
		{GL_INVALID_OPERATION, "GL_INVALID_OPERATION"},
		{GL_STACK_OVERFLOW, "GL_STACK_OVERFLOW"},
		{GL_STACK_UNDERFLOW, "GL_STACK_UNDERFLOW"},
		{GL_OUT_OF_MEMORY, "GL_OUT_OF_MEMORY"},
		{GL_INVALID_FRAMEBUFFER_OPERATION, "GL_INVALID_FRAMEBUFFER_OPERATION"},
		{GL_INVALID_FRAMEBUFFER_OPERATION_EXT, "GL_INVALID_FRAMEBUFFER_OPERATION_EXT"},
		{GL_TABLE_TOO_LARGE, "GL_TABLE_TOO_LARGE"},
		{GL_TABLE_TOO_LARGE_EXT, "GL_TABLE_TOO_LARGE_EXT"},
		{GL_TEXTURE_TOO_LARGE_EXT, "GL_TEXTURE_TOO_LARGE_EXT"},
	};

	while (true) {
		GLenum errorCode = glGetError();
		if (errorCode == GL_NO_ERROR)
			break;

        if (not sourceFile.empty()) {
		    auto filename = std::filesystem::path(sourceFile).filename().string();
		    std::cerr << filename << "(" << sourceLine <<"): ";
	    }

		auto& errorName = codeToName.at(errorCode);
		std::cerr << "OpenGL Error 0x"<< std::hex << std::uppercase << std::setw(4) << std::setfill('0') << (int)errorCode << std::dec << ": " << errorName.data() << "\n";
	}
}


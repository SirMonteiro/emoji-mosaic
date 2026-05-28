#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "image.h"
#include "generate_emoji_data.h"

#include <stb/stb_image.h>
#include <stb/stb_image_write.h>

static void glfw_error_callback(int error, const char *description)
{
  std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
  (void)window;
  glViewport(0, 0, width, height);
}

// Helper: load image file into OpenGL texture using stb_image
static bool LoadTextureFromFile(const char *filename, GLuint *out_texture, int *out_width, int *out_height)
{
  stbi_set_flip_vertically_on_load(true);
  int channels = 0;
  unsigned char *data = stbi_load(filename, out_width, out_height, &channels, STBI_rgb_alpha);
  if (!data)
    return false;

  GLenum format = GL_RGBA;

  GLuint tex;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  // glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, *out_width, *out_height, 0, format, GL_UNSIGNED_BYTE, data);
  // glBindTexture(GL_TEXTURE_2D, 0);

  stbi_image_free(data);

  *out_texture = tex;
  return true;
}

static GLuint CompileShader(GLenum type, const char *src)
{
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char buf[512];
    glGetShaderInfoLog(s, sizeof(buf), nullptr, buf);
    std::fprintf(stderr, "Shader compile error: %s\n", buf);
    glDeleteShader(s);
    return 0;
  }
  return s;
}

static GLuint LinkProgram(GLuint vs, GLuint fs)
{
  GLuint p = glCreateProgram();
  glAttachShader(p, vs);
  glAttachShader(p, fs);
  glLinkProgram(p);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char buf[512];
    glGetProgramInfoLog(p, sizeof(buf), nullptr, buf);
    std::fprintf(stderr, "Program link error: %s\n", buf);
    glDeleteProgram(p);
    return 0;
  }
  return p;
}




int main(int argc, char **argv)
{

  if (argc > 1 && std::strcmp(argv[1], "--generate-emoji-data") == 0) {
    return generate_emoji_data();
  }

  if (!glfwInit()) {
    glfwSetErrorCallback(glfw_error_callback);
    std::fprintf(stderr, "Failed to initialize GLFW\n");
		return EXIT_FAILURE;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  #ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
  #endif

    unsigned int width = 800;
    unsigned int height = 600;
    GLFWwindow *window = glfwCreateWindow(width, height, "Emoji image transform", nullptr, nullptr);
    if (!window)
    {
      std::fprintf(stderr, "Failed to create GLFW window\n");
      glfwTerminate();
      return EXIT_FAILURE;
    }

	glfwMakeContextCurrent(window);
  // Initialize GL loader (GLAD)
  if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
    std::fprintf(stderr, "Failed to initialize GLAD\n");
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_FAILURE;
  }
  glViewport(0, 0, width, height);
  glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

  // Setup Dear ImGui context
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;  // Enable Gamepad Controls

  // ImGui configurations
  ImGui::StyleColorsDark();

  // Setup Platform/Renderer backends
  ImGui_ImplGlfw_InitForOpenGL(window, true); // Second param install_callback=true will install GLFW callbacks and chain to existing ones.
  ImGui_ImplOpenGL3_Init();

  std::printf("OpenGL: %s\n", glGetString(GL_VERSION));
	std::printf("GLSL: %s\n", glGetString(GL_SHADING_LANGUAGE_VERSION));

  // Loads main image and TextureEmojiAtlas pngs into OpenGL textures, and display a giant emoji in center of the window with a variable index;


  // Load textures before entering render loop
  GLuint atlas_tex = 0;
  int atlas_w = 0, atlas_h = 0;
  if (!LoadTextureFromFile("emoji_atlas.png", &atlas_tex, &atlas_w, &atlas_h))
  {
    std::fprintf(stderr, "Failed to load emoji_atlas.png\n");
  }

  GLuint main_tex = 0;
  int main_w = 0, main_h = 0;
  if (!LoadTextureFromFile("target.png", &main_tex, &main_w, &main_h)) {
    std::fprintf(stderr, "Failed to load target.png\n");
  }

  FILE *fileEmojidata = std::fopen("emoji_data.bin", "r");
  if (!fileEmojidata) {
    std::perror("Failed to open emoji_data.bin");
    glfwTerminate();
    return EXIT_FAILURE;
  }
  std::fseek(fileEmojidata, 0, SEEK_END);
  long file_size = std::ftell(fileEmojidata);
  std::rewind(fileEmojidata);

  int data_count = file_size / sizeof(EmojiData);

  EmojiData *emojiData = (EmojiData *)std::malloc(file_size);
  size_t read_count = std::fread(emojiData, sizeof(EmojiData), data_count, fileEmojidata);
  std::fclose(fileEmojidata);

  // Emoji atlas cell size assumption (pixels). Adjust if your atlas uses a different cell size.
  const int cell_size = 32;
  int cols = atlas_w > 0 ? (atlas_w / cell_size) : 0;
  int rows = atlas_h > 0 ? (atlas_h / cell_size) : 0;
  int total_emojis = cols * rows;

  int emoji_index = 0;

  // Create a simple shader + quad to render background
  const char *vs_src = "#version 330 core\n"
    "layout(location=0) in vec2 aPos;\n"
    "layout(location=1) in vec2 aTex;\n"
    "out vec2 vTex;\n"
    "uniform vec4 uUV;\n"
    "void main() { vTex = mix(uUV.xy, uUV.zw, aTex); gl_Position = vec4(aPos, 0.0, 1.0); }\n";

  const char *fs_src = "#version 330 core\n"
    "in vec2 vTex;\n"
    "out vec4 FragColor;\n"
    "uniform sampler2D uTexture;\n"
    "void main() { FragColor = texture(uTexture, vTex); }\n";

  GLuint vs = CompileShader(GL_VERTEX_SHADER, vs_src);
  GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fs_src);
  GLuint bg_prog = 0;
  GLuint quadVAO = 0, quadVBO = 0, quadEBO = 0;
  if (vs && fs) {
    bg_prog = LinkProgram(vs, fs);
    glDeleteShader(vs);
    glDeleteShader(fs);

    float verts[] = {
      -1.0f, -1.0f, 0.0f, 0.0f,
       1.0f, -1.0f, 1.0f, 0.0f,
       1.0f,  1.0f, 1.0f, 1.0f,
      -1.0f,  1.0f, 0.0f, 1.0f
    };
    unsigned int idxs[] = {0,1,2, 2,3,0};
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glGenBuffers(1, &quadEBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(idxs), idxs, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);
  }

  while (!glfwWindowShouldClose(window)) {
		glfwPollEvents();

    // Start the Dear ImGui frame
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    // ImGui::ShowDemoWindow();

    // Simple UI to pick emoji index and show images
    ImGui::Begin("Controls");
    if (total_emojis > 0) {
      ImGui::SliderInt("Emoji Index", &emoji_index, 0, total_emojis - 1);
      ImGui::Text("Atlas: %dx%d  cells: %dx%d  total: %d", atlas_w, atlas_h, cols, rows, total_emojis);
    } else {
      ImGui::Text("Atlas not loaded or invalid size");
    }

    if (main_tex != 0) {
      ImGui::Text("Main image");
      ImGui::Image((ImTextureID)(intptr_t)main_tex, ImVec2(128, 128));
    }
    ImGui::End();

    // Prepare ImGui draw data
    ImGui::Render();

    // Clear then render background quad using atlas as fullscreen background
    // use avg color from emoji_data to clear color
    if (total_emojis > 0 && emoji_index < data_count) {
      EmojiData entry = emojiData[emoji_index];
      glClearColor(entry.r / 255.0f, entry.g / 255.0f, entry.b / 255.0f, 1.0f);
    } else {
      glClearColor(0.1f, 0.64f, 0.64f, 1.0f);
    }

    // glClearColor(0.1f, 0.64f, 0.64f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    if (bg_prog != 0 && quadVAO != 0 && atlas_tex != 0 && total_emojis > 0) {
      int idx = emoji_index;
      int col = idx % cols;
      int row = idx / cols;

      // UVs: because we flipped vertically on load, the V coordinates must be inverted
      float u0 = (col * cell_size) / (float)atlas_w;
      float v1 = 1.0f - (row * cell_size) / (float)atlas_h;
      float u1 = ((col + 1) * cell_size) / (float)atlas_w;
      float v0 = 1.0f - ((row + 1) * cell_size) / (float)atlas_h;

      glUseProgram(bg_prog);
      GLint loc = glGetUniformLocation(bg_prog, "uUV");
      glUniform4f(loc, u0, v0, u1, v1);
      GLint texLoc = glGetUniformLocation(bg_prog, "uTexture");
      glUniform1i(texLoc, 0);

      glActiveTexture(GL_TEXTURE0);
      glBindTexture(GL_TEXTURE_2D, atlas_tex);
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

      glBindVertexArray(quadVAO);
      glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
      glBindVertexArray(0);
      glUseProgram(0);
    }

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
	}

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  // Cleanup GL resources
  // textures
  // Note: check non-zero before deleting
  // atlas and main textures
  // delete textures
  // shader program and buffers
  // quad buffers
  // (if created)
  // atlas_tex, main_tex, bg_prog, quadVBO, quadEBO, quadVAO
  if (atlas_tex) glDeleteTextures(1, &atlas_tex);
  if (main_tex) glDeleteTextures(1, &main_tex);
  if (bg_prog) glDeleteProgram(bg_prog);
  if (quadVBO) glDeleteBuffers(1, &quadVBO);
  if (quadEBO) glDeleteBuffers(1, &quadEBO);
  if (quadVAO) glDeleteVertexArrays(1, &quadVAO);

  glfwDestroyWindow(window);
  glfwTerminate();
  return EXIT_SUCCESS;
}

#include <crow.h>

#include <string>

#include "kestrel/kestrel.hpp"

// Hello world: serves the web map page on :8000. Usage: kestrel-pipeline [web_dir]
// web_dir must be relative (Crow's static-file helper rejects absolute paths).
int main(int argc, char** argv) {
  const std::string web_dir = argc > 1 ? argv[1] : "apps/pipeline/web";

  crow::SimpleApp app;
  CROW_ROUTE(app, "/")([&web_dir] {
    crow::response res;
    res.set_static_file_info(web_dir + "/index.html");
    return res;
  });
  CROW_ROUTE(app, "/version")([] { return std::string(kestrel::version()); });

  app.port(8000).bindaddr("0.0.0.0").multithreaded().run();
}

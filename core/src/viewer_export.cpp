#include "gitcad/viewer_export.hpp"

#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <corecrt_math_defines.h>

namespace gitcad {

std::string ViewerExport::toBase64(const std::vector<std::uint8_t>& data) {
    static const char* table =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string result;
    result.reserve(((data.size() + 2) / 3) * 4);

    std::size_t i = 0;
    while (i + 3 <= data.size()) {
        std::uint32_t n = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        result.push_back(table[(n >> 18) & 0x3F]);
        result.push_back(table[(n >> 12) & 0x3F]);
        result.push_back(table[(n >> 6) & 0x3F]);
        result.push_back(table[n & 0x3F]);
        i += 3;
    }

    std::size_t remaining = data.size() - i;
    if (remaining == 1) {
        std::uint32_t n = data[i] << 16;
        result.push_back(table[(n >> 18) & 0x3F]);
        result.push_back(table[(n >> 12) & 0x3F]);
        result.push_back('=');
        result.push_back('=');
    } else if (remaining == 2) {
        std::uint32_t n = (data[i] << 16) | (data[i + 1] << 8);
        result.push_back(table[(n >> 18) & 0x3F]);
        result.push_back(table[(n >> 12) & 0x3F]);
        result.push_back(table[(n >> 6) & 0x3F]);
        result.push_back('=');
    }

    return result;
}

std::string ViewerExport::htmlTemplate() {
    return R"HTML(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<title>__TITLE__</title>
<style>
  body { margin: 0; overflow: hidden; background: #1c1b19; font-family: sans-serif; }
  #info { position: absolute; top: 10px; left: 10px; color: #cdccca; z-index: 10; }
  #info span.before { color: #dd6974; }
  #info span.after { color: #6daa45; }
</style>
</head>
<body>
<div id="info">__LEGEND__</div>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/build/three.min.js"></script>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/examples/js/loaders/STLLoader.js"></script>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/examples/js/controls/OrbitControls.js"></script>
<script>
const scene = new THREE.Scene();
scene.background = new THREE.Color(0x1c1b19);

const camera = new THREE.PerspectiveCamera(60, window.innerWidth/window.innerHeight, 0.1, 10000);
camera.position.set(50, 50, 50);

const renderer = new THREE.WebGLRenderer({antialias: true});
renderer.setSize(window.innerWidth, window.innerHeight);
document.body.appendChild(renderer.domElement);

const controls = new THREE.OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;

scene.add(new THREE.AmbientLight(0xffffff, 0.6));
const dirLight = new THREE.DirectionalLight(0xffffff, 0.8);
dirLight.position.set(1, 1, 1);
scene.add(dirLight);

function base64ToArrayBuffer(base64) {
    const binary = atob(base64);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) bytes[i] = binary.charCodeAt(i);
    return bytes.buffer;
}

const loader = new THREE.STLLoader();
const box = new THREE.Box3();
let meshCount = 0;

function addMesh(base64Data, color, opacity, wireframe) {
    if (!base64Data) return;
    const buffer = base64ToArrayBuffer(base64Data);
    const geometry = loader.parse(buffer);
    geometry.computeVertexNormals();
    const material = new THREE.MeshPhongMaterial({
        color: color, transparent: opacity < 1, opacity: opacity, wireframe: wireframe,
        side: THREE.DoubleSide
    });
    const mesh = new THREE.Mesh(geometry, material);
    scene.add(mesh);
    box.expandByObject(mesh);
    meshCount++;
}

addMesh("__BEFORE_B64__", 0xdd6974, 0.35, true);
addMesh("__AFTER_B64__", 0x6daa45, 1.0, false);

if (meshCount > 0) {
    const center = box.getCenter(new THREE.Vector3());
    const size = box.getSize(new THREE.Vector3()).length();
    camera.position.copy(center).add(new THREE.Vector3(size, size, size).multiplyScalar(0.6));
    controls.target.copy(center);
    controls.update();
}

function animate() {
    requestAnimationFrame(animate);
    controls.update();
    renderer.render(scene, camera);
}
animate();

window.addEventListener('resize', () => {
    camera.aspect = window.innerWidth / window.innerHeight;
    camera.updateProjectionMatrix();
    renderer.setSize(window.innerWidth, window.innerHeight);
});
</script>
</body>
</html>
)HTML";
}

void ViewerExport::generateSingleView(const std::filesystem::path& outputHtml,
                                       const std::vector<std::uint8_t>& stlData,
                                       const std::string& title) {
    std::string html = htmlTemplate();

    std::string legend = "<b>" + title + "</b>";
    std::string b64 = toBase64(stlData);

    auto replace = [&html](const std::string& key, const std::string& value) {
        std::size_t pos = html.find(key);
        if (pos != std::string::npos) html.replace(pos, key.size(), value);
    };

    replace("__TITLE__", title);
    replace("__LEGEND__", legend);
    replace("__BEFORE_B64__", "");
    replace("__AFTER_B64__", b64);

    std::ofstream out(outputHtml, std::ios::trunc);
    out << html;
}

void ViewerExport::generateDiffView(const std::filesystem::path& outputHtml,
                                     const std::vector<std::uint8_t>& beforeData,
                                     const std::vector<std::uint8_t>& afterData,
                                     const std::string& title) {
    std::string html = htmlTemplate();

    std::string legend = "<b>" + title + "</b><br><span class='before'>red wireframe = before</span><br><span class='after'>green solid = after</span>";
    std::string beforeB64 = toBase64(beforeData);
    std::string afterB64 = toBase64(afterData);

    auto replace = [&html](const std::string& key, const std::string& value) {
        std::size_t pos = html.find(key);
        if (pos != std::string::npos) html.replace(pos, key.size(), value);
    };

    replace("__TITLE__", title);
    replace("__LEGEND__", legend);
    replace("__BEFORE_B64__", beforeB64);
    replace("__AFTER_B64__", afterB64);

    std::ofstream out(outputHtml, std::ios::trunc);
    out << html;
}

namespace {

// Renders a single DXF entity as an SVG element with the given color/opacity.
std::string entityToSvg(const DxfEntity& e, const std::string& color, double opacity, double fontSize) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3);
    std::string strokeAttrs = "stroke=\"" + color + "\" stroke-opacity=\"" +
        std::to_string(opacity) + "\" stroke-width=\"1.5\" vector-effect=\"non-scaling-stroke\"";

    switch (e.type) {
        case DxfEntityType::Line:
            if (e.points.size() >= 2) {
                oss << "<line x1=\"" << e.points[0].first << "\" y1=\"" << -e.points[0].second
                    << "\" x2=\"" << e.points[1].first << "\" y2=\"" << -e.points[1].second
                    << "\" " << strokeAttrs << " />";
            }
            break;
        case DxfEntityType::Circle:
            if (!e.points.empty()) {
                oss << "<circle cx=\"" << e.points[0].first << "\" cy=\"" << -e.points[0].second
                    << "\" r=\"" << e.radius << "\" fill=\"none\" " << strokeAttrs << " />";
            }
            break;
        case DxfEntityType::Arc:
            if (!e.points.empty()) {
                double cx = e.points[0].first, cy = e.points[0].second;
                double startRad = e.startAngle * M_PI / 180.0;
                double endRad = e.endAngle * M_PI / 180.0;
                double x1 = cx + e.radius * std::cos(startRad);
                double y1 = cy + e.radius * std::sin(startRad);
                double x2 = cx + e.radius * std::cos(endRad);
                double y2 = cy + e.radius * std::sin(endRad);
                oss << "<path d=\"M " << x1 << " " << -y1 << " A " << e.radius << " " << e.radius
                    << " 0 0 0 " << x2 << " " << -y2 << "\" fill=\"none\" " << strokeAttrs << " />";
            }
            break;
        case DxfEntityType::LwPolyline:
            if (e.points.size() >= 2) {
                oss << "<polyline points=\"";
                for (const auto& p : e.points) {
                    oss << p.first << "," << -p.second << " ";
                }
                oss << "\" fill=\"none\" " << strokeAttrs << " />";
            }
            break;
        case DxfEntityType::Text:
            if (!e.points.empty() && !e.text.empty()) {
                double x = e.points[0].first, y = -e.points[0].second;
                double svgRotation = -e.rotation;
                double baselineOffset = fontSize * 0.85;

                // Anchor point is shifted in LOCAL (unrotated) space — just straight
                // down, exactly like the horizontal-text case. The rotate transform
                // below pivots around the ORIGINAL insertion point (x, y), and SVG
                // automatically rotates this shifted anchor along with it. No manual
                // trigonometry needed — doing both manual shift math AND a rotate
                // transform double-rotates the offset and cancels it out.
                double localY = y + baselineOffset;

                oss << "<text x=\"" << x << "\" y=\"" << localY
                    << "\" fill=\"" << color << "\" fill-opacity=\"" << opacity
                    << "\" font-size=\"" << fontSize << "\" "
                    << "transform=\"rotate(" << svgRotation << " " << x << " " << y << ")\">"
                    << e.text << "</text>";
            }
            break;
        default:
            break;
    }
    return oss.str();
}

// Computes a bounding box across all entities so the SVG viewBox fits everything.
void expandBounds(const DxfEntity& e, double& minX, double& minY, double& maxX, double& maxY) {
    for (const auto& p : e.points) {
        minX = std::min(minX, p.first - e.radius);
        maxX = std::max(maxX, p.first + e.radius);
        minY = std::min(minY, p.second - e.radius);
        maxY = std::max(maxY, p.second + e.radius);
    }
}

}

void ViewerExport::generateDxfDiffView(const std::filesystem::path& outputHtml,
                                        const DrawingDiffResult& diff,
                                        const std::string& fileName) {
    double minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9;

    // First pass: compute bounds only, so font size can scale with drawing size.
    for (const auto& e : diff.unchanged) expandBounds(e, minX, minY, maxX, maxY);
    for (const auto& e : diff.removed) expandBounds(e, minX, minY, maxX, maxY);
    for (const auto& e : diff.added) expandBounds(e, minX, minY, maxX, maxY);

    if (minX > maxX) { minX = -50; minY = -50; maxX = 50; maxY = 50; }

    double drawingSpan = std::max(maxX - minX, maxY - minY);
    double fontSize = std::max(0.5, drawingSpan * 0.01);

    std::ostringstream svgBody;
    for (const auto& e : diff.unchanged) svgBody << entityToSvg(e, "#7a7974", 0.8, fontSize) << "\n";
    for (const auto& e : diff.removed) svgBody << entityToSvg(e, "#d163a7", 0.7, fontSize) << "\n";
    for (const auto& e : diff.added) svgBody << entityToSvg(e, "#6daa45", 1.0, fontSize) << "\n";

    double flippedMinY = -maxY;
    double flippedMaxY = -minY;

    double padding = std::max(1.0, (maxX - minX) * 0.1);
    double viewX = minX - padding;
    double viewY = flippedMinY - padding;
    double viewW = (maxX - minX) + padding * 2;
    double viewH = (flippedMaxY - flippedMinY) + padding * 2;

    std::ostringstream html;
    html << R"(<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>GitCAD Drawing Diff</title>
<style>
  body { margin: 0; font-family: sans-serif; background: #1c1b19; color: #cdccca; }
  #info { padding: 12px 16px; background: #171614; border-bottom: 1px solid #393836; }
  #legend span { margin-right: 16px; }
  .added { color: #6daa45; } .removed { color: #d163a7; } .unchanged { color: #7a7974; }
  svg { display: block; width: 100vw; height: calc(100vh - 60px); background: #201f1d; }
</style></head>
<body>
<div id="info">
  <div><strong>)" << fileName << R"(</strong></div>
  <div id="legend">
    <span class="added">&#9632; Added ()" << diff.added.size() << R"()</span>
    <span class="removed">&#9632; Removed ()" << diff.removed.size() << R"()</span>
    <span class="unchanged">&#9632; Unchanged ()" << diff.unchangedCount << R"()</span>
  </div>
</div>
<svg viewBox=")" << viewX << " " << viewY << " " << viewW << " " << viewH << R"(" preserveAspectRatio="xMidYMid meet">
)" << svgBody.str() << R"(
</svg>
</body></html>)";

    std::ofstream out(outputHtml);
    out << html.str();
}

} // namespace gitcad
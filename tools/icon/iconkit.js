// iconkit.js: helpers for rendering an OS X app icon with three.js r128 through render-scene.
// Write scenes in ES5 (var, function), like this file.
var IK = {};

IK.log = function (m) { window.webkit.messageHandlers.log.postMessage(String(m)); };

// Seeded pseudo random numbers, so squiggles and noise come out the same on every run.
IK.random = function (seed) {
  var s = seed >>> 0;
  return function () { s = (s * 1664525 + 1013904223) >>> 0; return s / 4294967296; };
};

// A material colour from an sRGB hex value (the renderer works in linear light).
IK.color = function (hex) { return new THREE.Color(hex).convertSRGBToLinear(); };

// A texture painted by draw(context, width, height) on a 2D canvas.
IK.texture = function (w, h, draw, linear) {
  var c = document.createElement("canvas"); c.width = w; c.height = h;
  draw(c.getContext("2d"), w, h);
  var t = new THREE.CanvasTexture(c);
  t.anisotropy = 8;
  if (!linear) t.encoding = THREE.sRGBEncoding;
  return t;
};

// Fine monochrome noise over a base colour, for paper, wood, rubber.
IK.noiseTexture = function (size, r, g, b, amount, seed, stretchX) {
  return IK.texture(size, size, function (ctx, w, h) {
    var img = ctx.createImageData(w, h), d = img.data, rnd = IK.random(seed || 1), sx = stretchX || 1, n = 0;
    for (var y = 0; y < h; y++) for (var x = 0; x < w; x++) {
      if (x % sx === 0) n = (rnd() - 0.5) * 2 * amount;
      var i = (y * w + x) * 4;
      d[i] = Math.max(0, Math.min(255, r + n)); d[i + 1] = Math.max(0, Math.min(255, g + n));
      d[i + 2] = Math.max(0, Math.min(255, b + n)); d[i + 3] = 255;
    }
    ctx.putImageData(img, 0, 0);
  });
};

IK.makeRenderer = function () {
  var r = new THREE.WebGLRenderer({ alpha: true, antialias: true, preserveDrawingBuffer: true });
  r.setPixelRatio(1);
  r.setClearColor(0x000000, 0);
  r.outputEncoding = THREE.sRGBEncoding;
  r.shadowMap.enabled = true;
  r.shadowMap.type = THREE.PCFSoftShadowMap;
  return r;
};

// A studio environment for reflections: a bright soft box overhead, a dim horizon, a dark floor,
// and tall light panels to the front left and front right (+z is toward the viewer, u = 0.25).
IK.environment = function (renderer) {
  var t = IK.texture(512, 256, function (g, w, h) {
    var grad = g.createLinearGradient(0, 0, 0, h);
    grad.addColorStop(0.0, "#ffffff"); grad.addColorStop(0.16, "#f4f4f4"); grad.addColorStop(0.27, "#777777");
    grad.addColorStop(0.5, "#3c3c3c"); grad.addColorStop(0.52, "#242424"); grad.addColorStop(1.0, "#141414");
    g.fillStyle = grad; g.fillRect(0, 0, w, h);
    g.fillStyle = "#ffffff";
    g.fillRect(w * 0.10, h * 0.20, w * 0.06, h * 0.50);
    g.fillRect(w * 0.375, h * 0.24, w * 0.018, h * 0.44);
    g.fillRect(w * 0.62, h * 0.28, w * 0.04, h * 0.2);
  });
  var s = new THREE.Scene();
  s.add(new THREE.Mesh(new THREE.SphereGeometry(10, 48, 24), new THREE.MeshBasicMaterial({ map: t, side: THREE.BackSide })));
  var p = new THREE.PMREMGenerator(renderer);
  var env = p.fromScene(s, 0.03).texture;
  p.dispose();
  return env;
};

// The key light of the 10.9 style: from above, standing slightly behind the object by default,
// which suits an object lying flat. extent is half the width the shadow map covers.
// opts.x and opts.z place the light (at height 10); for a standing object bring it in front,
// for example { x: -1.5, z: 3.5 }, so the faces toward the viewer are lit. opts.key and
// opts.fill set the strengths of the key light and of the fill.
IK.addLights = function (scene, extent, opts) {
  opts = opts || {};
  scene.add(new THREE.HemisphereLight(0xffffff, 0x555555, opts.fill === undefined ? 0.45 : opts.fill));
  var key = new THREE.DirectionalLight(0xffffff, opts.key === undefined ? 0.75 : opts.key);
  key.position.set(opts.x === undefined ? -0.6 : opts.x, 10, opts.z === undefined ? -1.6 : opts.z);
  key.castShadow = true;
  key.shadow.mapSize.set(2048, 2048);
  var c = key.shadow.camera; c.left = -extent; c.right = extent; c.top = extent; c.bottom = -extent; c.near = 1; c.far = 30;
  key.shadow.bias = -0.0006; key.shadow.normalBias = 0.01;
  scene.add(key);
  return key;
};

// The soft black drop shadow on the desk: a plane at y = 0 whose alpha comes from a distance function.
// distance(x, z) gives the distance in scene units from the object's footprint (negative inside).
IK.groundShadow = function (extent, distance, layers) {
  var size = 256;
  var t = IK.texture(size, size, function (g, w, h) {
    var img = g.createImageData(w, h), d = img.data;
    for (var j = 0; j < h; j++) for (var i = 0; i < w; i++) {
      var x = ((i + 0.5) / w * 2 - 1) * extent, z = ((j + 0.5) / h * 2 - 1) * extent;
      var dist = distance(x, z), a = 0;
      for (var k = 0; k < layers.length; k++) {
        var u = Math.max(0, Math.min(1, (dist + layers[k].inside) / (layers[k].blur + layers[k].inside)));
        var f = 1 - u * u * (3 - 2 * u);
        a = a + (1 - a) * f * layers[k].opacity;
      }
      d[(j * w + i) * 4 + 3] = Math.round(a * 255);
    }
    g.putImageData(img, 0, 0);
  }, true);
  var m = new THREE.Mesh(new THREE.PlaneGeometry(extent * 2, extent * 2),
    new THREE.MeshBasicMaterial({ map: t, color: 0x000000, transparent: true, depthWrite: false }));
  m.rotation.x = -Math.PI / 2; m.position.y = 0.001; m.renderOrder = -1;
  return m;
};

// Distance from a point to a rectangle centred on (cx, cz), turned by angle, with half sizes hx, hz.
// angle is the rectangle's rotation.y: pass the same value the object is turned by.
IK.rectDistance = function (x, z, cx, cz, hx, hz, angle) {
  var c = Math.cos(angle), s = Math.sin(angle), dx = x - cx, dz = z - cz;
  var lx = Math.abs(dx * c - dz * s) - hx, lz = Math.abs(dx * s + dz * c) - hz;
  var ox = Math.max(lx, 0), oz = Math.max(lz, 0);
  return Math.sqrt(ox * ox + oz * oz) + Math.min(Math.max(lx, lz), 0);
};

// Zooms and shifts the camera's projection so the given objects fill the frame the way a system
// icon does: nearly edge to edge, resting on the bottom margin like an icon on the Dock's shelf. margins gives the clear space
// to leave, as fractions of the frame; the defaults are { top: 0.03, bottom: 0.04, side: 0.03 }.
// Only the objects are measured; the ground shadow may run past the edge.
IK.frame = function (camera, objects, margins) {
  margins = margins || {};
  var top = margins.top === undefined ? 0.03 : margins.top;
  var bottom = margins.bottom === undefined ? 0.04 : margins.bottom;
  var side = margins.side === undefined ? 0.03 : margins.side;
  camera.updateMatrixWorld(true); camera.updateProjectionMatrix();
  var x0 = Infinity, x1 = -Infinity, y0 = Infinity, y1 = -Infinity, v = new THREE.Vector3();
  objects.forEach(function (o) {
    o.updateMatrixWorld(true);
    o.traverse(function (m) {
      if (!m.isMesh) return;
      var p = m.geometry.attributes.position;
      for (var i = 0; i < p.count; i++) {
        v.fromBufferAttribute(p, i).applyMatrix4(m.matrixWorld).project(camera);
        if (v.x < x0) x0 = v.x; if (v.x > x1) x1 = v.x; if (v.y < y0) y0 = v.y; if (v.y > y1) y1 = v.y;
      }
    });
  });
  var s = Math.min((1 - 2 * side) * 2 / (x1 - x0), (1 - top - bottom) * 2 / (y1 - y0));
  var cx = (x0 + x1) / 2;
  var m = new THREE.Matrix4().set(s, 0, 0, -cx * s, 0, s, 0, -y0 * s - 1 + 2 * bottom, 0, 0, 1, 0, 0, 0, 0, 1);
  camera.projectionMatrix.premultiply(m);
  camera.projectionMatrixInverse.copy(camera.projectionMatrix).invert();
};

// A camera looking at target from the given elevation above the desk (degrees).
IK.camera = function (elevation, distance, target, fov) {
  var c = new THREE.PerspectiveCamera(fov || 20, 1, 0.1, 100), e = elevation * Math.PI / 180;
  c.position.set(target.x, target.y + distance * Math.sin(e), target.z + distance * Math.cos(e));
  c.lookAt(target);
  return c;
};

// Shapes the shadow in a finished canvas the way a system icon's is: a tight, dark contact shadow
// that hugs the object and is gone within a few percent of the frame, so it never ends in a cut at
// the frame edge. Solid pixels (the object) are untouched. reach is the blur radius, as a fraction
// of the frame, of the zone round the object where shadow survives.
IK.finishShadow = function (canvas, reach) {
  var w = canvas.width, h = canvas.height, ctx = canvas.getContext("2d");
  var img = ctx.getImageData(0, 0, w, h), d = img.data, n = w * h;
  var solid = new Float32Array(n), near = new Float32Array(n), tmp = new Float32Array(n), i, x, y;
  for (i = 0; i < n; i++) { solid[i] = Math.max(0, Math.min(1, (d[i * 4 + 3] / 255 - 0.85) / 0.1)); near[i] = solid[i]; }
  var r = Math.max(1, Math.round((reach === undefined ? 0.016 : reach) * w)), span = 2 * r + 1;
  function blur(src, dst, count, step, lines, lineStep) {
    for (var l = 0; l < lines; l++) {
      var base = l * lineStep, sum = 0, k;
      for (k = -r; k <= r; k++) sum += src[base + Math.max(0, Math.min(count - 1, k)) * step];
      for (k = 0; k < count; k++) {
        dst[base + k * step] = sum / span;
        sum += src[base + Math.min(count - 1, k + r + 1) * step] - src[base + Math.max(0, k - r) * step];
      }
    }
  }
  for (var pass = 0; pass < 3; pass++) { blur(near, tmp, w, 1, h, w); blur(tmp, near, h, w, w, 1); }
  var band = 0.02;
  function ramp(p, size) { var e = Math.max(0, Math.min(1, Math.min(p + 0.5, size - p - 0.5) / (band * size))); return e * e * (3 - 2 * e); }
  for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
    i = y * w + x;
    var t = Math.max(0, Math.min(1, (near[i] - 0.02) / 0.38)), keep = t * t * (3 - 2 * t);
    d[i * 4 + 3] = Math.round(d[i * 4 + 3] * (solid[i] + (1 - solid[i]) * keep) * ramp(x, w) * ramp(y, h));
  }
  ctx.putImageData(img, 0, 0);
};

// Renders the icon once and hands it to render-scene at 1024 pixels (icon_512x512@2x.png, for
// Retina displays) and at 512 pixels (icon_512x512.png, which the Finder and the Dock need:
// they ignore an icon that has only the 1024-pixel image). The system scales these to every
// smaller size. build(renderer) returns { scene, camera }. The frame is drawn at twice the
// size and halved, which gives smoother edges than the renderer's own antialiasing.
IK.renderIcon = function (build) {
  var renderer = IK.makeRenderer(), px = 1024;
  renderer.setSize(px * 2, px * 2, false);
  var made = build(renderer);
  renderer.render(made.scene, made.camera);
  var canvas = document.createElement("canvas"); canvas.width = px; canvas.height = px;
  canvas.getContext("2d").drawImage(renderer.domElement, 0, 0, px * 2, px * 2, 0, 0, px, px);
  IK.finishShadow(canvas);
  window.webkit.messageHandlers.save.postMessage({ name: "icon_512x512@2x.png", data: canvas.toDataURL("image/png") });
  var half = document.createElement("canvas"); half.width = px / 2; half.height = px / 2;
  half.getContext("2d").drawImage(canvas, 0, 0, px, px, 0, 0, px / 2, px / 2);
  window.webkit.messageHandlers.save.postMessage({ name: "icon_512x512.png", data: half.toDataURL("image/png") });
  window.webkit.messageHandlers.done.postMessage("");
};

// Renders any other picture the same way and saves it under the given file name at each of the
// given pixel sizes, for example IK.renderImage(build, { "General.png": 32, "General@2x.png": 64 }).
IK.renderImage = function (build, files) {
  var renderer = IK.makeRenderer(), px = 1024;
  renderer.setSize(px * 2, px * 2, false);
  var made = build(renderer);
  renderer.render(made.scene, made.camera);
  var canvas = document.createElement("canvas"); canvas.width = px; canvas.height = px;
  canvas.getContext("2d").drawImage(renderer.domElement, 0, 0, px * 2, px * 2, 0, 0, px, px);
  IK.finishShadow(canvas);
  Object.keys(files).forEach(function (name) {
    var cur = canvas, size = files[name];
    while (cur.width / 2 >= size) {                       // halve step by step for a clean reduction
      var half = document.createElement("canvas"); half.width = cur.width / 2; half.height = cur.width / 2;
      half.getContext("2d").drawImage(cur, 0, 0, cur.width, cur.width, 0, 0, half.width, half.width);
      cur = half;
    }
    if (cur.width !== size) {
      var out = document.createElement("canvas"); out.width = size; out.height = size;
      out.getContext("2d").drawImage(cur, 0, 0, cur.width, cur.width, 0, 0, size, size);
      cur = out;
    }
    window.webkit.messageHandlers.save.postMessage({ name: name, data: cur.toDataURL("image/png") });
  });
  window.webkit.messageHandlers.done.postMessage("");
};

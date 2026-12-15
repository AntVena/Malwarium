// debug.js: the inspector around the engine's inspection build. Everything it does goes
// through main_web.cpp's mal_dbg_* hooks; window.mal is the module, for driving it from
// a console.
(function () {
  'use strict';
  var $ = function (id) { return document.getElementById(id); };
  var mod = null;
  var paused = false;
  var selected = 0;     // the gesture index the scrubber and loop act on
  var petIndex = 0;

  function send(btn, pressed) {
    mod._mal_button(btn, pressed ? 1 : 0);
    var el = document.querySelector('.key[data-btn="' + btn + '"]');
    if (el) el.classList.toggle('down', pressed);
  }

  function setPaused(on) {
    paused = on;
    mod._mal_dbg_pause(on ? 1 : 0);
    $('pause').textContent = on ? 'PLAY' : 'PAUSE';
    $('pause').classList.toggle('on', on);
  }

  function emoteName(i) { return mod.UTF8ToString(mod._mal_dbg_emote_name(i)); }

  function selectEmote(i) {
    selected = i;
    document.querySelectorAll('#emotes button').forEach(function (b, j) {
      b.classList.toggle('on', j === i);
    });
    $('scrub').max = String(mod._mal_dbg_emote_length(i) - 1);
  }

  function playEmote(i) {
    selectEmote(i);
    mod._mal_dbg_emote(i, 0);
  }

  function wear(i) {
    var n = mod._mal_dbg_creature_count();
    petIndex = (i + n) % n;
    mod._mal_dbg_wear(petIndex);
    $('pets').value = String(petIndex);
  }

  function applyZoom() {
    var px = 240 * parseInt($('zoom').value, 10);
    $('screen').style.width = $('screen').style.height = px + 'px';
    drawGrid();
  }

  // The 128-logical grid the art is authored on, over the 224 active canvas inside the
  // 8px bezel: where a glyph's pixels are supposed to land.
  function drawGrid() {
    var old = $('gridOverlay');
    if (old) old.remove();
    if (!$('grid').checked) return;
    var z = parseInt($('zoom').value, 10);
    var c = document.createElement('canvas');
    c.id = 'gridOverlay';
    c.width = c.height = 240 * z;
    var g = c.getContext('2d');
    g.strokeStyle = 'rgba(31,195,230,0.18)';
    g.lineWidth = 1;
    for (var i = 0; i <= 128; ++i) {
      var p = Math.round((8 + i * 1.75) * z) + 0.5;
      g.beginPath(); g.moveTo(p, 8 * z); g.lineTo(p, 232 * z); g.stroke();
      g.beginPath(); g.moveTo(8 * z, p); g.lineTo(232 * z, p); g.stroke();
    }
    document.querySelector('.panel').appendChild(c);
  }

  function readout() {
    var playing = mod._mal_dbg_emote_playing();
    $('beat').textContent = 'beat ' + mod._mal_dbg_beat();
    if (playing >= 0) {
      var b = mod._mal_dbg_emote_beat();
      $('emoteRead').textContent = emoteName(playing) + ' ' + b + '/' + mod._mal_dbg_emote_length(playing);
      if (playing === selected) { $('scrub').value = String(b); $('scrubRead').textContent = String(b); }
    } else {
      $('emoteRead').textContent = '-';
      if ($('loop').checked && !paused) mod._mal_dbg_emote(selected, 0);
    }
    requestAnimationFrame(readout);
  }

  function wire() {
    var n = mod._mal_dbg_emote_count();
    for (var i = 0; i < n; ++i) {
      var b = document.createElement('button');
      b.textContent = (i + 1) % 10 + ' ' + emoteName(i) + ' (' + mod._mal_dbg_emote_length(i) + ')';
      b.addEventListener('click', playEmote.bind(null, i));
      $('emotes').appendChild(b);
    }
    var keep = document.createElement('option');
    keep.textContent = "(the save's pet)";
    keep.disabled = keep.selected = true;
    $('pets').appendChild(keep);
    var pets = mod._mal_dbg_creature_count();
    for (var p = 0; p < pets; ++p) {
      var o = document.createElement('option');
      o.value = String(p);
      o.textContent = mod.UTF8ToString(mod._mal_dbg_creature_id(p));
      $('pets').appendChild(o);
    }
    $('pets').addEventListener('change', function () { wear(parseInt($('pets').value, 10)); });
    $('prevPet').addEventListener('click', function () { wear(petIndex - 1); });
    $('nextPet').addEventListener('click', function () { wear(petIndex + 1); });

    $('pause').addEventListener('click', function () { setPaused(!paused); });
    $('step1').addEventListener('click', function () { mod._mal_dbg_step(1); });
    $('step4').addEventListener('click', function () { mod._mal_dbg_step(4); });
    $('speed').addEventListener('input', function () {
      mod._mal_dbg_speed(parseInt($('speed').value, 10));
      $('speedRead').textContent = $('speed').value + '%';
    });
    $('stopEmote').addEventListener('click', function () {
      $('loop').checked = false;
      mod._mal_dbg_emote(-1, 0);
    });
    // Scrubbing holds the clock, so the beat on screen is the one the slider names.
    $('scrub').addEventListener('input', function () {
      setPaused(true);
      mod._mal_dbg_emote(selected, parseInt($('scrub').value, 10));
      $('scrubRead').textContent = $('scrub').value;
    });
    $('zoom').addEventListener('change', applyZoom);
    $('grid').addEventListener('change', drawGrid);

    document.querySelectorAll('.key').forEach(function (el) {
      var btn = parseInt(el.dataset.btn, 10);
      el.addEventListener('pointerdown', function () { send(btn, true); });
      el.addEventListener('pointerup', function () { send(btn, false); });
      el.addEventListener('pointerleave', function () { if (el.classList.contains('down')) send(btn, false); });
    });
    var KEYS = { KeyZ: 0, KeyX: 1, KeyC: 2 };
    window.addEventListener('keydown', function (e) {
      if (e.repeat) return;
      if (e.code in KEYS) { send(KEYS[e.code], true); return; }
      if (e.code === 'Space') { e.preventDefault(); setPaused(!paused); }
      else if (e.code === 'Period') mod._mal_dbg_step(1);
      else if (e.code === 'BracketLeft') wear(petIndex - 1);
      else if (e.code === 'BracketRight') wear(petIndex + 1);
      else if (/^Digit\d$/.test(e.code)) {
        var d = parseInt(e.code.slice(5), 10);
        var i = d === 0 ? 9 : d - 1;
        if (i < n) playEmote(i);
      }
    });
    window.addEventListener('keyup', function (e) { if (e.code in KEYS) send(KEYS[e.code], false); });

    selectEmote(0);
    applyZoom();
    requestAnimationFrame(readout);
  }

  Malwarium().then(function (m) { mod = m; window.mal = m; wire(); });
})();

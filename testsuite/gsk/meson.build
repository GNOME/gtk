compare_render = executable('compare-render',
  ['compare-render.c', '../reftests/reftest-compare.c', 'replay-node.c'],
  dependencies: libgtk_private_dep,
  c_args: common_cflags + ['-DGTK_COMPILATION'],
)

node_parser = executable('node-parser', 
  [ 'node-parser.c' ],
  link_with: testutils_lib,
  dependencies: libgtk_dep,
  c_args: common_cflags,
)

serialize = executable('serialize',
  [ 'serialize.c' ],
  link_with: testutils_lib,
  dependencies: libgtk_dep,
  c_args: common_cflags,
)

compare_render_tests = [
  'arithmetic-bounds',
  'arithmetic-bounds-k3',
  'arithmetic-only-k3',
  'bicubic-identical',
  'big-box-glyph',
  'big-checkerboard',
  'big-checkerboard-scaled-down',
  'big-checkerboard-scaled-down-nearest',
  'big-checkerboard-scaled-down2',
  'blend-difference',
  'blend-modes',
  'blend-invisible-child',
  'blend-in-rotate',
  'blend-normal',
  'blurred-lines',
  'blur-child-bounds-oversize',
  'blur-clip',
  'blur-contents-outside-of-clip',
  'blur-huge-contents-outside-of-clip',
  'blur-scaled',
  'blur-separable',
  'border-bottom-right',
  'border-circle-with-non-pixel-aligned-center',
  'border-colorstates',
  'border-one-rounded',
  'border-opacity',
  'border-snap-widths',
  'border-zero-width-color',
  'borders-rotated',
  'borders-scaled',
  'bug-early-exit-doesnt-clear-clip-mask',
  'cairo-coordinates',
  'cairo-translations',
  'clip-all-clipped-issue-7044',
  'clip-all-snaps',
  'clip-contained',
  'clip-coordinates-2d',
  'clip-coordinates-nocairo',
  'clip-in-rounded-clip1',
  'clip-in-rounded-clip2',
  'clip-in-rounded-clip3',
  'clip-in-smaller-rounded-clip',
  'clip-intersection-background',
  'clip-intersection-fail-opacity',
  'clip-mask-clip',
  'clip-mask-opacity-tracking',
  'clip-mask-restore-failure',
  'clip-mask-rotations',
  'clip-mask-with-clip-mask',
  'clip-mask-with-contained-clip',
  'clip-mask-wrap-mode',
  'clip-nested1',
  'clip-translate-offscreen',
  'clipped-repeat',
  'clipped_rounded_clip',
  'color-blur0',
  'color-dodge-nan',
  'color-matrix-clip-align',
  'color-matrix-identity',
  'color-matrix-merge',
  'color-matrix-parsing',
  'color-states',
  'composite-rotated-mask',
  'composite-source-all-opaque-with-complex-mask',
  'container-bilevel-opacity',
  'copy-paste',
  'copy-paste-transformed',
  'copy-transform-order',
  'component-transfer-levels',
  'component-transfer-linear',
  'composite-clipped-source',
  'composite-everything',
  'conic-gradient-premultiplied-nocairo',
  'conic-gradient-with-64-colorstops',
  'container-single-child-offscreen-for-opacity',
  'crossfade-clip-both-children',
  'cross-fade-clipped-with-huge-children',
  'cross-fade-in-opacity',
  'cross-fade-in-rotate',
  'css-background',
  'dihedral',
  'dihedral-f',
  'displacement',
  'displacement2',
  'displacement3',
  'dmabuf-mipmap',
  'empty-blend',
  'empty-blur',
  'empty-border',
  'empty-cairo',
  'empty-clip',
  'empty-color',
  'empty-color-matrix',
  'empty-container',
  'empty-copy',
  'empty-cross-fade',
  'empty-debug',
  'empty-glshader',
  'empty-inset-shadow',
  'empty-linear-gradient',
  'empty-mask',
  'empty-opacity',
  'empty-outset-shadow',
  'empty-paste',
  'empty-repeat',
  'empty-rounded-clip',
  'empty-shadow',
  'empty-texture',
  'empty-transform',
  'fill',
  'fill2',
  'fill-clipped',
  'fill-fractional-translate-gradient',
  'fill-fractional-translate',
  'fill-huge-path',
  'fill-node-without-path',
  'fill-opacity',
  'fill-scale-alignment-nocairo',
  'fill-scaled-up',
  'fill-scale-up-with-bad-clip',
  'fill-subpixel-offsets-horizontal-nocairo',
  'fill-subpixel-offsets-vertical-nocairo',
  'fill-subpixel-shift-nocairo',
  'fill-unaligned',
  'fill-unaligned-translate',
  'fill-tiny-3d-scale-nocairo',
  'fill-with-3d-contents-nocairo',
  'globals-stress',
  'glyph-cache-overflow',
  'glyph-cache-overflow-slices',
  'glyph-hinting-none',
  'glyph-hinting-slight',
  'glyph-hinting-position-nocairo',
  'glyph-subpixel-position',
  'glyph-scaling',
  'glyph-antialias',
  'gradient-premultiply-end-values',
  'gradient-with-lots-of-colorstops-double-clips',
  'huge-height',
  'huge-height-hdr',
  'huge-width',
  'huge-width-hdr',
  'inset-shadow-multiple',
  'inter-hinting',
  'inter-optical-scaling',
  'invalid-transform',
  'isolation',
  'issue-3615',
  'issue-8184',
  'linear-gradient-averages-nocairo',
  'linear-gradient-interpolation-nocairo',
  'linear-gradient-3d-nocairo',
  'linear-gradient-nonorthogonal-scale',
  'linear-gradient-pad-color',
  'linear-gradient-premultiplied-nocairo',
  'linear-gradient-unpremultiplied-nocairo',
  'linear-gradient-with-64-colorstops',
  'lots-of-offscreens',
  'mask',
  'mask-clipped-inverted-alpha',
  'mask-empty-mask',
  'mask-empty-source',
  'mask-half-pixel',
  'mask-modes',
  'mask-modes-in-opacity',
  'mask-modes-with-alpha',
  'mask-texture-color-alpha',
  'mask-with-opacity-nondisjoint-source',
  'memoryformats',
  'mipmap-generation-later',
  'mipmap-with-1x1',
  'nested-rounded-clips',
  'occlusion-wrong-rect-contains',
  'offscreen-forced-downscale',
  'offscreen-forced-downscale-all-clipped',
  'offscreen-fractional-translate',
  'offscreen-pixel-alignment-nocairo',
  'offscreen-pixel-alignment2',
  'opacity-blocks-clear',
  'opacity_clip',
  'opacity-colormatrix-combinations',
  'opacity-overdraw',
  'opacity-overlapping-children',
  'outset-shadow-corner-blur',
  'outset-shadow-corner-blur-huge-nocairo',
  'outset-shadow-corner-blur-normal',
  'outset-shadow-corner-blur-tiny',
  'outset_shadow_offset_both',
  'outset_shadow_offset_x',
  'outset_shadow_offset_y',
  'outset_shadow_rounded_top',
  'outset-shadow-outline-clipped',
  'outset-shadow-scale-offset',
  'outset_shadow_simple',
  'paste-behind-clip',
  'paste-no-porter-duff',
  'paste-occluded',
  'paste-with-depth',
  'premul-color',
  'radial-gradient-pad-color',
  'radial-gradient-premultiplied-nocairo',
  'radial-gradient-with-64-colorstops',
  'repeat',
  'repeating-linear-gradient-edge-colors',
  'repeating-radial-gradient-edge-colors',
  'repeat-color',
  'repeat-child-bounds',
  'repeat-empty-child-bounds',
  'repeat-huge-overdraw',
  'repeat-negative-coords',
  'repeat-no-repeat',
  'repeat-node-tiling-horizontal',
  'repeat-node-tiling-vertical',
  'repeat-none-child-bounds',
  'repeat-noninteger-nocairo',
  'repeat-pad-noninteger-child-bounds',
  'repeat-reflect-pixel-alignment',
  'repeat-repeat',
  'repeat-repeats',
  'repeat-repeats-nested',
  'repeat-scaling',
  'repeat-snap',
  'repeat-texture',
  'repeat-tiny-nocairo',
  'repeat-unaligned-bounds',
  'repeating-gradient-scaled',
  'reuse-of-texture-nested-in-offscreens',
  'rounded-clip-intersection-background',
  'rounded-clip-with-huge-bounds',
  'scale-textures-negative-ngl',
  'scale-up-down',
  'scaled-cairo',
  'scaled-texture',
  'scaled-texture-scale',
  'scaled-texture-scale-clip-nocairo',
  'scale0-crash',
  'shadow-alignment',
  'shadow-alignment-snap',
  'shadow-behind',
  'shadow-clip-contents',
  'shadow-dont-double-clip',
  'shadow-huge-offset',
  'shadow-huge-offset-multiple',
  'shadow-huge-offsets-that-are-clipped',
  'shadow-in-opacity',
  'shadow-offset-clip',
  'shadow-offset-to-outside-clip',
  'shadow-opacity',
  'shadow-replay-nocairo',
  'shadow-texture-formats',
  'shrink-rounded-border',
  'small-cairo-node-fractional-edge-case',
  'stroke',
  'stroke-bounds-miter-limit',
  'stroke-clipped',
  'stroke-fractional-translate-gradient',
  'stroke-fractional-translate',
  'stroke-huge-path',
  'stroke-opacity',
  'stroke-scale-alignment-nocairo',
  'stroke-tiny-3d-scale-nocairo',
  'stroke-unaligned',
  'stroke-unaligned-translate',
  'stroke-with-3d-contents-nocairo',
  'subpixel-positioning',
  'subpixel-positioning-hidpi-nocairo',
  'subpixel-positioning-via-translate',
  'text-color-mix',
  'text-glyph-lsb',
  'text-mixed-color-nocairo',
  'text-mixed-color-colrv1',
  'text-tiny-3d-scale-nocairo',
  'texture-all-snaps',
  'texture-coords',
  'texture-offscreen-mipmap',
  'texture-scale-filters-nocairo',
  'texture-scale-magnify-10000x',
  'texture-scale-magnify-rotate',
  'texture-scale-nearest-noninteger-scaled',
  'texture-scale-nearest-vs-linear',
  'texture-scale-offset',
  'texture-scale-stripes',
  'texture-url',
  'transform-huge-child',
  'transform-huge-child-3d-nocairo',
  'transform-in-transform',
  'transform-in-transform-in-transform',
  'transform-scale-too-small-nocairo',
  'transform-to-image-nocairo',
  'yuv-matrix-d3d12',
  'yuv-matrix-dmabuf-nv12',
  'yuv-matrix-dmabuf-rgba',
  'yuv-matrix-dmabuf-yuyv',
  'yuv-matrix-memory-nv12',
  'yuv-matrix-memory-rgba',
  'yuv-matrix-memory-yuyv',
  'z-transform-clipping-bounds-nocairo',
  'zero-length-path-stroke',
]

tests_with_rounding_issues = [
  'arithmetic-snap',
  'turbulence-basic',
  'turbulence-clouds',
  'turbulence-coarse',
  'turbulence-fine',
  'turbulence-fractal',
  'turbulence-seed1',
  'turbulence-turbulence',
  'turbulence-transformed',
]

tests_with_blur = [
  'fill-get-image-out-of-bounds',
  'shadow-huge-offset-multiple-blurred',
  'stroke-get-image-out-of-bounds',
]

# These tests use dmabufs and fail in testrunners that have
# dmabuf support but no access to /dev/udmabuf.
# For that purpose we add them to the 'needs-udmabuf' suite
# with this list
needs_udmabuf = [
  'yuv-matrix-dmabuf-nv12',
  'yuv-matrix-dmabuf-rgba',
  'yuv-matrix-dmabuf-yuyv',
]

# These tests are either slow or need lots of memory.
# So we don't run them in parallel with other such tests to not
# cause CI failures
demanding_tests = [
  'huge-height',
  'huge-height-hdr',
  'huge-width',
  'huge-width-hdr',
  'lots-of-offscreens',
]

# these are too sensitive to differences in the renderers
# to run in ci, but still useful to keep around
informative_render_tests = [
  'big-glyph',
  'empty-text',
  'huge-glyph',
  'rounded-clip-in-clip-nocairo', # both cairo and gl fail this one
  'text-missing-glyph', # https://gitlab.gnome.org/GNOME/pango/-/merge_requests/718
]

renderers = [
  { 'name': 'cairo' },
  { 'name': 'gl' },
]
if broadway_enabled
  renderers += [
    { 'name': 'broadway' }
  ]
endif
if have_vulkan
  renderers += [
    { 'name': 'vulkan' }
  ]
endif

variants = {
  'plain': '--plain',
  'flip': '--flip',
  'rotate': '--rotate',
  'repeat': '--repeat',
  'mask': '--mask',
  'replay': '--replay',
  'clip': '--clip',
  'colorflip': '--colorflip',
  'opaque': '--opaque',
  'serialize': '--serialize',
}

compare_xfails = {
  'gl': {
    'big-checkerboard': ['clipped'], # 6444
    'blur-child-bounds-oversize': ['clip'], # 6450
    'cairo-coordinates': ['serialize'],
    'clip-mask-rotations': ['replay'], # changes transform order causing rotated offscreen
    'rounded-clip-with-huge-bounds': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'], # 6532
    'yuv-matrix-dmabuf-nv12': ['serialize'],
    'yuv-matrix-dmabuf-yuyv': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'],
  },
  'vulkan': {
    'big-checkerboard': ['clip'], # 6444
    'blur-child-bounds-oversize': ['clip'], # 6450
    'cairo-coordinates': ['serialize'],
    'clip-mask-rotations': ['replay'], # changes transform order causing rotated offscreen
    'repeat-repeats-nested': ['clip'], # 6522
    'repeating-radial-gradient-edge-colors': ['colorflip'],
    'rounded-clip-with-huge-bounds': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'], # 6532
    'yuv-matrix-dmabuf-nv12': ['serialize'],
    'yuv-matrix-dmabuf-yuyv': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'],
  },
  'cairo': {
    'cairo-coordinates': ['serialize'],
    'clip-mask-rotations': ['replay'], # changes transform order causing rotated offscreen
    'inter-hinting': ['flip', 'rotate'],
    'inter-optical-scaling': ['flip', 'rotate'],
    'fill-fractional-translate': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'],
    'fill-fractional-translate-gradient': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'],
    'stroke-fractional-translate': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'],
    'stroke-fractional-translate-gradient': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'],
    'yuv-matrix-dmabuf-nv12': ['serialize'],
    'yuv-matrix-dmabuf-yuyv': ['plain','flip','rotate','repeat','mask','replay','clip','colorflip', 'serialize'],
  }
}

testlists = [
  {
    'tests': compare_render_tests,
    'extra_args': [],
  },
  {
    'tests': tests_with_rounding_issues,
    'extra_args': ['--tolerance=2'],
  },
  {
    'tests': tests_with_blur,
    'extra_args': ['--tolerance=5'],
  },
]

foreach testlist : testlists
  foreach renderer : renderers
    renderer_name = renderer.get('name')
    renderer_xfails = compare_xfails.get(renderer_name, { })

    foreach testname : testlist.get('tests')
      test_xfails = renderer_xfails.get(testname, [])
      exclude_term = '-no' + renderer_name

      suites = [
        'gsk',
        'gsk-compare',
        'gsk-' + renderer_name,
        'gsk-compare-' + renderer_name,
      ]

      test_env = [
        'GSK_RENDERER=' + renderer_name,
        'GTK_A11Y=test',
        'G_TEST_SRCDIR=@0@'.format(meson.current_source_dir()),
        'G_TEST_BUILDDIR=@0@'.format(meson.current_build_dir()),
        'TEST_FONT_DIR=@0@/fonts'.format(meson.current_source_dir())
      ]

      if ((not testname.contains(exclude_term)))

        foreach variant : variants.keys()
          extra_suites = [ 'gsk-compare-' + variant + '-' + renderer_name ]
          if test_xfails.contains(variant) or (renderer_name == 'cairo' and variant == 'clip')
            extra_suites += ['failing']
          endif
          if needs_udmabuf.contains(testname)
            extra_suites += ['needs-udmabuf']
          endif
          test('compare ' + renderer_name + ' ' + testname + ' ' + variant, compare_render,
            protocol: 'tap',
            args: [
              '--tap',
              '-k',
            ] + testlist.get('extra_args') +
            [
              variants.get(variant),
              '--output', join_paths(meson.current_build_dir(), 'compare', renderer_name),
              join_paths(meson.current_source_dir(), 'compare', testname + '.node'),
              join_paths(meson.current_source_dir(), 'compare', testname + '.png'),
            ],
            env: test_env,
            suite: suites + extra_suites,
            is_parallel: not demanding_tests.contains (testname),
          )
        endforeach
      endif
    endforeach
  endforeach
endforeach

serialize_xfails = [
  'cairo-coordinates',
]

foreach testname : compare_render_tests
  extra_suites = []
  if serialize_xfails.contains(testname)
    extra_suites += ['failing']
  endif
  test('serialize ' + testname, serialize,
          protocol: 'tap',
          args: [
            '--tap',
            '-k',
            join_paths(meson.current_source_dir(), 'compare', testname + '.node'),
          ],
          env: test_env + [
            'GDK_DISABLE=gl,vulkan'
          ],
          suite: [ 'gsk', 'gsk-serialize', ] + extra_suites,
        )
  
endforeach

node_parser_tests = [
  'at-rule.node',
  'blend.node',
  'blend-unknown-mode.errors',
  'blend-unknown-mode.node',
  'blend-unknown-mode.ref.node',
  'border.node',
  'border-snap.node',
  'box-shadow.node',
  'cicp-nesting.errors',
  'cicp-nesting.node',
  'cicp-nesting.ref.node',
  'cairo.node',
  'color.node',
  'color2.node',
  'color3.node',
  'color4.node',
  'color-matrix.node',
  'color-matrix.ref.node',
  'component-transfer.node',
  'component-transfer.ref.node',
  'conic-gradient.node',
  'conic-gradient.ref.node',
  'crash1.errors',
  'crash1.node',
  'crash1.ref.node',
  'crash2.errors',
  'crash2.node',
  'crash2.ref.node',
  'crash3.node',
  'crash3.ref.node',
  'crash4.errors',
  'crash4.node',
  'crash4.ref.node',
  'debug.node',
  'debug-fail.node',
  'debug-fail.ref.node',
  'debug-fail.errors',
  'empty-blend.node',
  'empty-blend.ref.node',
  'empty-blur.node',
  'empty-blur.ref.node',
  'empty-border.node',
  'empty-border.ref.node',
  'empty-cairo.node',
  'empty-cairo.ref.node',
  'empty-clip.node',
  'empty-clip.ref.node',
  'empty-color.node',
  'empty-color.ref.node',
  'empty-color-matrix.node',
  'empty-color-matrix.ref.node',
  'empty-composite.node',
  'empty-composite.ref.node',
  'empty-component-transfer.node',
  'empty-component-transfer.ref.node',
  'empty-conic-gradient.node',
  'empty-conic-gradient.ref.node',
  'empty-container.node',
  'empty-container.ref.node',
  'empty-copy.node',
  'empty-copy.ref.node',
  'empty-cross-fade.node',
  'empty-cross-fade.ref.node',
  'empty-debug.node',
  'empty-debug.ref.node',
  'empty-fill.node',
  'empty-fill.ref.node',
  'empty-inset-shadow.node',
  'empty-inset-shadow.ref.node',
  'empty-isolation.node',
  'empty-isolation.ref.node',
  'empty-linear-gradient.node',
  'empty-linear-gradient.ref.node',
  'empty-mask.node',
  'empty-mask.ref.node',
  'empty-opacity.node',
  'empty-opacity.ref.node',
  'empty-outset-shadow.node',
  'empty-outset-shadow.ref.node',
  'empty-paste.node',
  'empty-paste.ref.node',
  'empty-radial-gradient.node',
  'empty-radial-gradient.ref.node',
  'empty-repeat.node',
  'empty-repeat.ref.node',
  'empty-repeating-linear-gradient.node',
  'empty-repeating-linear-gradient.ref.node',
  'empty-repeating-radial-gradient.node',
  'empty-repeating-radial-gradient.ref.node',
  'empty-rounded-clip.node',
  'empty-rounded-clip.ref.node',
  'empty-shadow.node',
  'empty-shadow.ref.node',
  'empty-stroke.node',
  'empty-stroke.ref.node',
  'empty-subsurface.node',
  'empty-subsurface.ref.node',
  'empty-text.node',
  'empty-text.ref.node',
  'empty-texture.node',
  'empty-texture.ref.node',
  'empty-texture-scale.node',
  'empty-texture-scale.ref.node',
  'empty-transform.node',
  'empty-transform.ref.node',
  'empty-turbulence.node',
  'fill.node',
  'fill.ref.node',
  'fill2.node',
  'fill2.ref.node',
  'fill3.node',
  'fill3.ref.node',
  'fill4.node',
  'fill4.ref.node',
  'fill5.node',
  'fill5.ref.node',
  'fill6.node',
  'fill6.ref.node',
  'fill-not-a-path.node',
  'fill-not-a-path.ref.node',
  'fill-not-a-path.errors',
  'glshader.node',
  'glshader.ref.node',
  'glshader.errors',
  'gradient-fail.node',
  'gradient-fail.ref.node',
  'gradient-fail.errors',
  'gradients.node',
  'gradients.ref.node',
  'huge-angle.node',
  'huge-angle.ref.node',
  'mask-modes.node',
  'mask-modes.ref.node',
  'no-unnecessary-names.node',
  'node-names.node',
  'node-names-everywhere.errors',
  'node-names-everywhere.node',
  'node-names-everywhere.ref.node',
  'radial-gradient.node',
  'radial-gradient.ref.node',
  'radial-gradient-start-end.errors',
  'radial-gradient-start-end.node',
  'radial-gradient-start-end.ref.node',
  'repeating-linear-gradient.node',
  'repeating-linear-gradient.ref.node',
  'repeating-radial-gradient.node',
  'repeating-radial-gradient.ref.node',
  'rounded-rect.node',
  'rounded-rect2.node',
  'rounded-rect2.ref.node',
  'shadow.node',
  'shadow-fail.node',
  'shadow-fail.ref.node',
  'shadow-fail.errors',
  'srgb-high-accuracy.node',
  'string-error.errors',
  'string-error.node',
  'string-error.ref.node',
  'stroke.node',
  'stroke.ref.node',
  'stroke2.node',
  'stroke2.ref.node',
  'testswitch.node',
  'text.node',
  'text-color.node',
  'text-fail.node',
  'text-fail.ref.node',
  'text-fail.errors',
  'text-font-blob.node',
  'text-font-blob.ref.node',
  'text-font-errors.node',
  'text-font-errors.ref.node',
  'text-font-errors.errors',
  'text-font-options.node',
  'text-font-options.ref.node',
  'text-font-options-error.node',
  'text-font-options-error.ref.node',
  'text-font-options-error.ref.errors',
  'text-no-color.node',
  'texture-fail.node',
  'texture-fail.ref.node',
  'texture-fail.errors',
  'texture-names.node',
  'texture-scale-filters.node',
  'texture-scale-filters.ref.node',
  'texture-scale-unknown-filter.errors',
  'texture-scale-unknown-filter.node',
  'texture-scale-unknown-filter.ref.node',
  'transform-fail.node',
  'transform-fail.ref.node',
  'transform-fail.errors',
  'turbulence.node',
  'turbulence.ref.node',
  # this fails in f40 since libpng changes the pngs while reencoding
  #'widgetfactory.node',
]

foreach test : node_parser_tests
  if test.endswith('.node')
    test('parser ' + test, node_parser,
      args: [
        join_paths(meson.current_source_dir(), 'nodeparser', test)
      ],
      env: [
        'GSK_RENDERER=opengl',
        'GTK_A11Y=test',
        'G_TEST_SRCDIR=@0@'.format(meson.current_source_dir()),
        'G_TEST_BUILDDIR=@0@'.format(meson.current_build_dir()),
        'FONTCONFIG_FILE=@0@/fonts/fonts.conf'.format(meson.current_source_dir()),
      ],
      protocol: 'exitcode',
      suite: [ 'gsk', 'gsk-nodeparser' ]
    )
  endif
endforeach

# offload does not work outside of linux
if os_linux
  offload = executable('offload',
    [ 'offload.c', 'gskrendernodeattach.c' ],
    link_with: testutils_lib,
    dependencies : libgtk_private_dep,
    c_args: common_cflags + [ '-DGTK_COMPILATION=1' ],
  )

  offload_tests = [
    'background.node',
    'background2.node',
    'bad-transform.node',
    'clipped.node',
    'complex-clip.node',
    'composite-after.node',
    'composite-before.node',
    'copied-no-offload.node',
    'copy-allows-offload.node',
    'deep.node',
    'move.node',
    'nested.node',
    'not-clipped.node',
    'simple.node',
    'source.node',
    'start_offloading.node',
    'stop_offloading.node',
    'transforms.node',
  ]

  foreach test : offload_tests
    if test.endswith('.node') and not test.endswith('.out')
      test('offload ' + test, offload,
        args: [
          join_paths(meson.current_source_dir(), 'offload', test)
        ],
        env: [
          'GTK_A11Y=test',
          'G_TEST_SRCDIR=@0@'.format(meson.current_source_dir()),
          'G_TEST_BUILDDIR=@0@'.format(meson.current_build_dir()),
          'GDK_DEBUG=force-offload:default-settings:no-portals',
        ],
        protocol: 'exitcode',
        suite: ['gsk', 'offload'],
      )
    endif
  endforeach

  no_color_offload_tests = [
    'default-cs.node',
    'yuv-variants-without-color.node',
  ]

  foreach test : no_color_offload_tests
    test('offload ' + test, offload,
      args: [
        join_paths(meson.current_source_dir(), 'offload', test)
      ],
      env: [
        'GTK_A11Y=test',
        'G_TEST_SRCDIR=@0@'.format(meson.current_source_dir()),
        'G_TEST_BUILDDIR=@0@'.format(meson.current_build_dir()),
        'GDK_DEBUG=force-offload:default-settings:no-portals',
        'GDK_WAYLAND_DISABLE=wp_color_manager_v1,wp_color_representation_manager_v1',
      ],
      protocol: 'exitcode',
      suite: ['gsk', 'offload'],
    )
  endforeach

  color_offload_tests = [
    'yuv-variants-with-color.node',
  ]

  foreach test : color_offload_tests
    test('offload ' + test, offload,
      args: [
        join_paths(meson.current_source_dir(), 'offload', test)
      ],
      env: [
        'GTK_A11Y=test',
        'G_TEST_SRCDIR=@0@'.format(meson.current_source_dir()),
        'G_TEST_BUILDDIR=@0@'.format(meson.current_build_dir()),
        'GDK_DEBUG=force-offload:color-mgmt:default-settings:no-portals',
        'REQUIRE_COLOR_PROTOCOLS=1',
      ],
      protocol: 'exitcode',
      suite: ['gsk', 'offload'],
    )
  endforeach

endif

tests = [
  [ 'normalize', [ 'normalize.c', '../reftests/reftest-compare.c' ] ],
  [ 'shader' ],
  [ 'opaque' ],
  [ 'path', [ 'path-utils.c' ] ],
  [ 'path-special-cases' ],
  ['path-intersect'],
]

test_cargs = []

foreach t : tests
  test_name = t.get(0)
  test_srcs = ['@0@.c'.format(test_name)] + t.get(1, [])
  test_extra_suites = t.get(2, [])

  test_exe = executable(test_name, test_srcs,
    dependencies : libgtk_dep,
    c_args : test_cargs + common_cflags,
  )

  test(test_name, test_exe,
    args: [ '--tap', '-k' ],
    protocol: 'tap',
    env: [
      'GSK_RENDERER=cairo',
      'GTK_A11Y=test',
      'G_TEST_SRCDIR=@0@'.format(meson.current_source_dir()),
      'G_TEST_BUILDDIR=@0@'.format(meson.current_build_dir())
    ],
    suite: [ 'gsk' ] + test_extra_suites,
  )
endforeach

internal_tests = [
  [ 'atlasallocator', ['atlasallocator.c', '../../gsk/gpu/gskatlasallocator.c' ] ],
  [ 'boundingbox'],
  [ 'curve', [ ], [ 'flaky' ]],
  [ 'curve-special-cases' ],
  [ 'curve-intersect' ],
  [ 'diff' ],
  [ 'half-float' ],
  [ 'not-diff' ],
  [ 'misc'],
  [ 'path-private' ],
  [ 'path-flaky', [ 'path-utils.c' ], [ 'flaky'] ],
  [ 'rect'],
  [ 'rounded-rect'],
  [ 'scaling', [ 'scaling.c', '../gdk/gdktestutils.c' ] ],
  [ 'transform' ],
]

foreach t : internal_tests
  test_name = t.get(0)
  test_srcs = ['@0@.c'.format(test_name)] + t.get(1, [])
  test_extra_suites = t.get(2, [])

  test_exe = executable(test_name,
    sources: test_srcs,
    dependencies : libgtk_private_dep,
    c_args : test_cargs + common_cflags + ['-DGTK_COMPILATION'],
  )

  test(test_name, test_exe,
    args: [ '--tap', '-k' ],
    protocol: 'tap',
    env: [
      'GSK_RENDERER=cairo',
      'GTK_A11Y=test',
      'G_TEST_SRCDIR=@0@'.format(meson.current_source_dir()),
      'G_TEST_BUILDDIR=@0@'.format(meson.current_build_dir())
    ],
    suite: [ 'gsk' ] + test_extra_suites,
  )
endforeach


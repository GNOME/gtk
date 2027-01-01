Title: The Node file format

GSK render nodes can be serialized and deserialized using APIs such as `gsk_render_node_serialize()` and `gsk_render_node_deserialize()`. The intended use for this is development - primarily the development of GTK - by allowing things such as creating testsuites and benchmarks, exchanging nodes in bug reports. GTK includes the `gtk4-node-editor` application for creating such test files.

The format is a text format that follows the [CSS syntax rules](https://drafts.csswg.org/css-syntax-3/). In particular, this means that every array of bytes will produce a render node when parsed, as there is a defined error recovery method. For more details on error handling, please refer to the documentation of the parsing APIs.

The grammar of a node text representation using [the CSS value definition syntax](https://drafts.csswg.org/css-values-3/#value-defs) looks like this:

    document: <@-rule>*<node>*
    @-rule: @cicp "name" { <property>* }
    node: container [ "name" ] { <node>* } | <node-type> [ "name" ] { <property>* } | "name"
    property: <property-name>: <node> | <value> ;

Each node has its own `<node-type>` and supports a custom set of properties, each with their own `<property-name>` and syntax. The following paragraphs document each of the nodes and their properties.

When serializing and the value of a property equals the default value, this value will not be serialized. Serialization aims to produce an output as small as possible.

To embed newlines in strings, use \A. To break a long string into multiple lines, escape the newline with a \.

# Names

### Nodes

Nodes can be given a name by adding a string after the `<node-type>` in their definition. That same node can then be used further down in the document by specifying just the name identifying the node.

### Textures

Just like nodes, textures can be referenced by name. See the section about textures below for a detailed discussion.

### Color states

Custom color states can be defined at the top of the document and then later referenced in the document. The section about color states explains it.

# Textures

Textures can be referenced in 3 different ways: They can either reference a previously defined texture by name, they can reference an external resource by URL or they can be described in detail by specifying all their properties. The external reference must be a URL to a valid image file in a format understood by [ctor@Gdk.Texture.new_from_bytes].

    texture: "name" | "name" <texture-definition>
    texture-definition: <url> | <memory-texture> | <dmabuf-texture> | <d3d12-texture>

### memory textures

| property    | syntax           | default  | printed     |
| ----------- | ---------------- | -------- | ----------- |
| format      | `<memoryformat>` | none     | always      |
| width       | `<integer>`      | none     | always      |
| height      | `<integer>`      | none     | always      |
| offset      | `<integer>{1,4}` | 0        | non-default |
| stride      | `<integer>{1,4}` | none     | always      |
| color-state | `<color-state>`  | srgb     | non-default |
| data        | `<image-data>`   | none     | always      |

Creates a [class@Gdk.MemoryTexture] with the properties mapping to the properties of [class@Gdk.MemoryTextureBuilder].

### dmabuf textures

| property      | syntax               | default     | printed     |
| ------------- | -------------------- | ----------- | ----------- |
| fourcc        | `<string>|<integer>` | none        | always      |
| width         | `<integer>`          | none        | always      |
| height        | `<integer>`          | none        | always      |
| premultiplied | `<boolean>`          | true        | non-default |
| offset        | `<integer>{1,4}`     | 0           | non-default |
| stride        | `<integer>{1,4}`     | none        | always      |
| color-state   | `<color-state>`      | *see below* | non-default |
| data          | `<image-data>`       | none        | always      |

Creates a [class@Gdk.DmabufTexture] with the properties mapping to the properties of [class@Gdk.DmabufTextureBuilder]. If no dmabuf texture can be created due to lack of support, a warning will be emitted and a fallback memory texture will be used.

The fourcc can be given either as a four-letter string, like "NV12" or using the literal number, in this case 842094158.

The default color state will be determined by the fourcc. If the fourcc defines an RGB format, it will use the srgb color state. If it defines a YUV format, the default color state will be the CICP 1/13/6/0, just as when [property@Gdk.DmabufTextureBuilder:color-state] is unset.

### D3D12 textures

| property      | syntax               | default     | printed     |
| ------------- | -------------------- | ----------- | ----------- |
| format        | `<integer>`          | none        | always      |
| width         | `<integer>`          | none        | always      |
| height        | `<integer>`          | none        | always      |
| premultiplied | `<boolean>`          | true        | non-default |
| color-state   | `<color-state>`      | srgb        | non-default |
| data          | `<image-data>`       | none        | always      |

Creates a `GdkD3d12Texture` with the properties mapping to the properties of `GdkD3d12TextureBuilder`. If no D3D12 texture can be created due to not
running on Windows, a warning will be emitted and a fallback memory texture will be used.

The format has to be given as a literal number, you can see [Microsoft's documentation](https://learn.microsoft.com/en-us/windows/win32/api/dxgiformat/ne-dxgiformat-dxgi_format) for a list.

### image data

Image data specifies the raw data of the resource. It has to include all padding data.

     image-data: <url> | string

If data is given as a URL, it needs to be tagged as application/gzip and be gzip encoded. The default encoding scheme may be adapted in the future.

If given as a string, it is a literal hex string. This is mainly intended for testing and debugging purposes. Whitespace inside the string is ignored. For example, "FF0000 ff" can be used to define the image data for a 1x1 red pixel RGBA8 image.

# Color states

Color states are represented either by an ident (for builtin ones) or a string
(for custom ones):

    color-state: <ident> | <string>

Custom color states can be defined at the beginning of the document, with an @‌cicp rule.

The format for @‌cicp rules is

    @‌cicp "name" {
      ...
    }

The following properties can be set for custom color states:

| property  | syntax           | default  | printed     |
| --------- | ---------------- | -------- | ----------- |
| primaries | `<integer>`      | 2        | always      |
| transfer  | `<integer>`      | 2        | always      |
| matrix    | `<integer>`      | 2        | always      |
| range     | `<range>`        | full     | non-default |

Note that the primaries, transfer and matrix properties always need
to be specified, since GTK does not allow creating color state objects
with these being set to 2 (== unspecified).

Range can have the following values:

    range: narrow | full

# Colors

Colors can be specified with a variation of the modern CSS color syntax:

    color(<color-state> <number> <number> <number> ["/" <number>])

The traditional syntax for sRGB colors still works as well:

    rgba(<number>, <number>, <number>, <number)
    rgb(<number, <number>, <number>)

# Rectangles

Rectangles can be specified just as four integers for x, y, width and height:

    rect: <number> <number> <number> <number>

Rounded rectangles use a CSS-like syntax:

    rounded-rect: <rect> [ "/" <number>{1,4} [ "/" <number>{1,4} ] ]

If there is one "/", the numbers after it specify the corner radii.
If there are two "/", the first set of numbers specifies the corner widths,
and the second set specifies the corner heights.

If there are less than 4 widths or heights specified, they are completed
according to the CSS "four sides" scheme.

If there are no widths or heights specified, they default to 0.

GTK also supports generalized rounded rectangles with superellipse arcs.

The wikipedia article about [superellipses](https://en.wikipedia.org/wiki/Superellipse)
explains these shapes and has helpful illustrations. The well-known
[squircle](https://en.wikipedia.org/wiki/Squircle) is an example of
a superellipse that has an exponent of 4.

If the exponent is 2, then a superellipse is just a regular ellipse, and a
generalized rounded rectangle with an exponent of 2 is just a regular rounded rectangle.

    gen-rounded-rect: <rect> [ "/" <number>{0,4} [ "/" <number>{0,4} [ "/" <non-negative-number-or-infinity>{1,4} ] ] ]

The first two sets of numbers specify widths and height in the same way
as rounded rects, the last set of numbers specifies superellipse exponents
for the corners. Exponents can be non-negative numbers or `infinity` (or `inf`).

If there are less than 4 exponents specified, they are completed
according to the CSS "four sides" scheme.

If there are no exponents specified, they default to 2.

The special cases with uniform corners look like this:

    0 0 100 100 / 10 / 20 / 4
    0 0 100 100 / 10 // 4
    0 0 100 100 /// 4

# Paths

The syntax for paths is as follows:

    path: "name" | <contour> | [ "name" ] "{" <contour>+ "}"

Paths can reference a previously defined path by name just like textures can.
When defining a named path, the long syntax must be used even when specifying a path with a single contour.

    contour: <string> | <gen-rounded-rect> | rect { … } | rounded-rect { … } | circle { … }

The string uses SVG path syntax.
The rounded-rect can be used as a shortcut for specifying a rounded rectangle
(if the corners are non-empty) or a rectangle.


The following properties can be set for rect contours:

| property    | syntax               | default            | printed     |
| ----------- | -------------------- | ------------------ | ----------- |
| outline     | `<rect>`             | 0 0 50 50          | always      |

The following properties can be set for rounded-rect contours:

| property    | syntax               | default            | printed     |
| ----------- | -------------------- | ------------------ | ----------- |
| outline     | `<gen-rounded-rect>` | 0 0 50 5           | always      |

The following properties can be set for circle contours:

| property    | syntax               | default            | printed     |
| ----------- | -------------------- | ------------------ | ----------- |
| center      | `<point>`            | 10 10              | always      |
| radius      | `<boolean>`          | 10                 | always      |

# Snapping

Various nodes have snapping properties. They are specified as up to four values
for the top, right, bottom, and left side respectively. If omitted, the values
for the left, bottom, or right side are set to the ones from the right, top,
and top side respectively, just like CSS borders/padding/margin.

    snap: <single-snap>{1,4}
    single-snap: none | ceil | floor | round | grow | shrink

The "grow" and "shrink" values map to one of "floor" or "ceil" depending on which
side they are used for.

# Nodes

### arithmetic

| property    | syntax           | default                | printed     |
| ----------- | ---------------- | ---------------------- | ----------- |
| bounds      | `<number>`       | 1                      | non-default |
| snap        | `<snap>`         | none                   | non-default |
| first       | `<node>`         | color { }              | always      |
| second      | `<node>`         | color { }              | always      |
| k           | `<number>{4}`    | 0 0 0 0                | always      |
| color-state | `<color-state>`  | srgb                   | non-default |

Creates a new arithmetic node, with an effect as described in the CSS
[filter effects spec](https://www.w3.org/TR/filter-effects-1/#elementdef-fecomposite).

### container

The **container** node is a special node that allows specifying a list of child nodes. Its contents follow the same rules as an empty document.

### blend

| property    | syntax           | default                | printed     |
| ----------- | ---------------- | ---------------------- | ----------- |
| bottom      | `<node>`         | color { }              | always      |
| mode        | `<blend-mode>`   | normal                 | non-default |
| top         | `<node>`         | color { }              | always      |
| color-state | `<color-state>`  | srgb                   | non-default |

Creates a node like `gsk_blend_node_new()` with the given properties.

Possible values for the mode property are:

    blend-mode: normal | multiply | screen | overlay | darken |
                lighten | color-dodge | color-burn | hard-light |
                soft-light | difference | exclusion | color |
                hue | saturation | luminosity

### blur

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| blur     | `<number>`       | 1                      | never       |
| child    | `<node>`         | color { }              | always      |
| radius   | `<number>{1,2}`  | 0.5                    | always      |

Creates a node like `gsk_blur_node_new()` with the given properties.

The "blur" property is a deprecated way to specify the blur radius
using units of doubles of the std deviation. Use the "radius" property
instead.

### border

| property    | syntax           | default                | printed     |
| ----------- | ---------------- | ---------------------- | ----------- |
| colors      | `<color>{1,4}`   | black                  | non-default |
| outline     | `<rounded-rect>` | 50                     | always      |
| snap        | `<snap>`         | none                   | non-default |
| border-snap | `<snap>`         | none                   | non-default |
| widths      | `<number>{1,4}`  | 1                      | non-default |

Creates a node like `gsk_border_node_new()` with the given properties.

For the color and width properties, the values follow the typical CSS order
of top, right, bottom, left. If the last/left value isn't given, the 2nd/right
value is used. If the 3rd/bottom value isn't given, the 1st/top value is used.
And if the 2nd/right value also isn't given, the 1st/top value is used for
every 4 values.

### cairo

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| bounds   | `<rect>`         | none                   | always      |
| pixels   | `<url>`          | none                   | non-default |
| script   | `<url>`          | none                   | non-default |

The pixels are a base64-encoded data url of png data. The script is
a base64-encoded data url of a cairo script.

### clip

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| clip     | `<rounded-rect>` | 50                     | always      |
| snap     | `<snap>`         | none                   | non-default |

Creates a node like `gsk_clip_node_new()` with the given properties.

As an extension, this node allows specifying a rounded rectangle for the
clip property. If that rectangle is indeed rounded, a node like
`gsk_rounded_clip_node_new()` will be created instead.

### color

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| bounds   | `<rect>`         | 50                     | always      |
| snap     | `<snap>`         | none                   | non-default |
| color    | `<color>`        | #FF00CC                | always      |

Creates a node like `gsk_color_node_new()` with the given properties.

The color is chosen as an error pink so it is visible while also reminding
people to change it.

### color-matrix

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| clip     | `<rect>`         | *see below*            | always      |
| snap     | `<snap>`         | none                   | non-default |
| matrix   | `<transform>`    | none                   | non-default |
| offset   | `<number>{4}`    | 0 0 0 0                | non-default |

Creates a node like `gsk_color_matrix_node_new()` with the given properties.

The clip will be set to the child's bounds if unspecified for backwards
compatibility reasons.

The matrix property accepts a <transform> for compatibility purposes, but you
should be aware that the allowed values are meant to be used on 3D transformations,
so their naming might appear awkward. However, it is always possible to use the
matrix3d() production to specify all 16 values individually.

### component-transfer

| property    | syntax           | default                | printed     |
| ----------- | ---------------- | ---------------------- | ----------- |
| child       | `<node>`         | color { }              | always      |
| clip        | `<rect>`         | *see below*            | always      |
| red         | `<transfer>`     | none                   | non-default |
| green       | `<transfer>`     | none                   | non-default |
| blue        | `<transfer>`     | none                   | non-default |
| alpha       | `<transfer>`     | none                   | non-default |
| color-state | `<color-state>`  | srgb                   | non-default |

Creates a node like `gsk_component_transfer_node_new()` with the given properties.

The clip will be set to the child's bounds if unspecified for backwards
compatibility reasons.

Possible values for the transfer properties are:

    transfer: none | levels(n) | linear(m,b) | gamma(amp,exp,ofs) |
              discrete(v1,…,vn) | table(v1,…,vn)

### conic-gradient

| property          | syntax            | default        | printed     |
| ----------------- | ----------------- | -------------- | ----------- |
| bounds            | `<rect>`          | 50             | always      |
| snap              | `<snap>`          | none           | non-default |
| center            | `<point>`         | 25, 25         | always      |
| rotation          | `<number>`        | 0              | non-default |
| stops             | `<color-stops>`   | 0 #AF0, 1 #F0C | always      |
| interpolation     | `<color-state>`   | srgb           | non-default |
| hue-interpolation | `<hue-interp>`    | shorter        | non-default |
| premultiplied     | `<boolean>`       | true           | non-default |

Creates a node like `gsk_conic_gradient_node_new()` with the given properties.

Possible values for the hue-interpolation property are:

    hue-interpolation: shorter | longer | increasing | decreasing

The syntax for color stops is:

    color-stops: <color-stop> { "," <color-stop> }*
    color-stop: <offset> [<transition-hint>] <color>
    offset: <number>
    transition-hint: <number>

The default value for transition hints is 0.5.

The premultiplied property determines whether colors are interpolated
in premultiplied form (as in CSS) or unpremultiplied form (as in SVG).

### composite

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| mask     | `<node>`         | color { }              | always      |
| operator | `<porter-duff>`  | source-over-dest       | always      |

Creates a node like `gsk_composite_node_new()` with the given properties.

Possible values for the operator property are:

    porter-duff: source | dest | source-over-dest | dest-over-source |
                 source-in-dest | dest-in-source | source-out-dest |
                 dest-out-source | source-atop-dest | dest-atop-source |
                 xor | clear

### copy

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |

Creates a copy node that retains the background for pasting by a paste
node as part of the child.

### cross-fade

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| end      | `<node>`         | color { }              | always      |
| progress | `<number>`       | 0.5                    | non-default |
| start    | `<node>`         | color { }              | always      |

Creates a node like `gsk_cross_fade_node_new()` with the given properties.

### debug

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| message  | `<string>`       | ""                     | non-default |

Creates a node like `gsk_debug_node_new()` with the given properties.

### displacement

| property     | syntax           | default                | printed     |
| ------------ | ---------------- | ---------------------- | ----------- |
| clip         | `<rect>`         | 50                     | always      |
| snap         | `<snap>`         | none                   | non-default |
| child        | `<node>`         | color { }              | always      |
| displacement | `<node>`         | color { }              | always      |
| max          | `<number>{1,2}`  | 5 5                    | non-default |
| scale        | `<number>{1,2}`  | 10 10                  | non-default |
| offset       | `<number>{1,2}`  | 0.5 0.5                | non-default |
| channels     | `<channel>{2}`   | red green              | non-default |

Creates a new displacement node, with an effect as described in the CSS
[filter effects spec](https://www.w3.org/TR/filter-effects-1/#feDisplacementMapElement)

Possible values for the channels property are:

    channel: red | green | blue | alpha

### fill

| property  | syntax          | default                | printed     |
| --------- | --------------- | ---------------------- | ----------- |
| child     | `<node>`        | *see below*            | always      |
| path      | `<path>`        | ""                     | always      |
| fill-rule | `<fill-rule>`   | winding                | always      |

Creates a node like `gsk_fill_node_new()` with the given properties.

The default child node is the default color node, but created with the
bounds of the path.

Possible values for the fill-rule property are:

    fill-rule: winding | even-odd

### glshader

| property   | syntax             | default                | printed     |
| ---------- | ------------------ | ---------------------- | ----------- |
| bounds     | `<rect>`           | 50                     | always      |
| sourcecode | `<string>`         | ""                     | always      |
| args       | `<uniform values>` | none                   | non-default |
| child1     | `<node>`           | none                   | non-default |
| child2     | `<node>`           | none                   | non-default |
| child3     | `<node>`           | none                   | non-default |
| child4     | `<node>`           | none                   | non-default |

Creates a GLShader node. The `sourcecode` must be a GLSL fragment shader.
The `args` must match the uniforms of simple types declared in that shader,
in order and comma-separated. The `child` properties must match the sampler
uniforms in the shader.

### inset-shadow

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| blur     | `<number>`       | 0                      | non-default |
| color    | `<color>`        | black                  | non-default |
| dx       | `<number>`       | 1                      | non-default |
| dy       | `<number>`       | 1                      | non-default |
| outline  | `<rounded-rect>` | 50                     | always      |
| snap     | `<snap>`         | none                   | non-default |
| spread   | `<number>`       | 0                      | non-default |

Creates a node like `gsk_inset_shadow_node_new()` with the given properties.

### isolation

| property  | syntax           | default                | printed     |
| --------- | ---------------- | ---------------------- | ----------- |
| child     | `<node>`         | color { }              | always      |
| isolation | `<isolations>`   | all                    | non-default |

Creates a node like `gsk_isolation_node_new()` with the given properties.

Possible values for the isolations property are:

    isolations: none | all | <isolation>* | not <isolation>*

    isolation: background | copy-paste

### linear-gradient

| property          | syntax            | default        | printed     |
| ----------------- | ----------------- | -------------- | ----------- |
| bounds            | `<rect>`          | 50             | always      |
| snap              | `<snap>`          | none           | non-default |
| start             | `<point>`         | 0 0            | always      |
| end               | `<point>`         | 0 50           | always      |
| stops             | `<color-stops>`   | 0 #AF0, 1 #F0C | always      |
| repeat            | `<repeat>`        | pad            | non-default |
| interpolation     | `<color-state>`   | srgb           | non-default |
| hue-interpolation | `<hue-interp>`    | shorter        | non-default |
| premultiplied     | `<boolean>`       | true           | non-default |

Creates a node like `gsk_linear_gradient_node_new()` with the given properties.

Possible values for the repeat property are:

    repeat: none | pad | repeat | reflect

The premultiplied property determines whether colors are interpolated
in premultiplied form (as in CSS) or unpremultiplied form (as in SVG).

### mask

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| source   | `<node>`         | color { }              | always      |
| mode     | `<mask-mode>`    | alpha                  | non-default |
| mask     | `<node>`         | color { }              | always      |

Creates a node like `gsk_mask_node_new()` with the given properties.

Possible values for the mode property are:

    mask-mode: alpha | inverted-alpha | luminance | inverted-luminance

### opacity

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| opacity  | `<number>`       | 0.5                    | non-default |

Creates a node like `gsk_transform_node_new()` with the given properties.

### outset-shadow

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| blur     | `<number>`       | 0                      | non-default |
| color    | `<color>`        | black                  | non-default |
| dx       | `<number>`       | 1                      | non-default |
| dy       | `<number>`       | 1                      | non-default |
| outline  | `<rounded-rect>` | 50                     | always      |
| snap     | `<snap>`         | none                   | non-default |
| spread   | `<number>`       | 0                      | non-default |

Creates a node like `gsk_outset_shadow_node_new()` with the given properties.

### paste

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| bounds   | `<rect>`         | 50                     | always      |
| snap     | `<snap>`         | none                   | non-default |
| depth    | `<number>`       | 0                      | non-default |

Paste the copied contents of a previous copy node. The 0-indexed depth
parameter defines the copy node to paste from.

### radial-gradient

| property          | syntax              | default        | printed     |
| ----------------- | ------------------- | -------------- | ----------- |
| bounds            | `<rect>`            | 50             | always      |
| snap              | `<snap>`            | none           | non-default |
|                   |                     |                |             |
| center            | `<point>`           | 25 25          | never       |
| hradius           | `<number>`          | 25             | never       |
| vradius           | `<number>`          | 25             | never       |
|                   |                     |                |             |
| start             | `<point>? <number>` | 25 25 0        | always      |
| end               | `<point>? <number>` | 25 25 25       | always      |
| aspect-ratio      | `<number>`          | 1              | non-default |
|                   |                     |                |             |
| stops             | `<color-stops>`     | 0 #AF0, 1 #F0C | always      |
| repeat            | `<repeat>`          | pad            | non-default |
| interpolation     | `<color-state>`     | srgb           | non-default |
| hue-interpolation | `<hue-interp>`      | shorter        | non-default |
| premultiplied     | `<boolean>`         | true           | non-default |

Creates a gradient like the SVG `<radialGradient>` element. The
`start` and `end` properties specify the start and end circles as
center point plus radius.

The optional `aspect-ratio` property allows turning both circles into
ellipses by scaling the X axis of both circles by the given amount.

A deprecated method exists when only using a single center for both
circles. In that case the `center`, `hradius`, `vradius`, `start` and
`end` properties are consulted to generate a node like with
`gsk_radial_gradient_node_new()`.

The premultiplied property determines whether colors are interpolated
in premultiplied form (as in CSS) or unpremultiplied form (as in SVG).

### repeat

| property     | syntax     | default                | printed     |
| ------------ | ---------- | ---------------------- | ----------- |
| bounds       | `<rect>`   | *bounds of child node* | non-default |
| snap         | `<snap>`   | none                   | non-default |
| child        | `<node>`   | color { }              | always      |
| child-bounds | `<rect>`   | *bounds of child node* | always      |
| child-snap   | `<snap>`   | none                   | non-default |

Creates a node like `gsk_repeat_node_new()` with the given properties.

### repeating-linear-gradient

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| bounds   | `<rect>`         | 50                     | always      |
| start    | `<point>`        | 0 0                    | always      |
| end      | `<point>`        | 0 50                   | always      |
| stops    | `<color-stops>`  | 0 #AF0, 1 #F0C         | always      |

Creates a node like `gsk_repeating_linear_gradient_node_new()` with the given
properties.

This node is deprecated. It is equal to using a linear-gradient, the only
difference is that the default value for the "repeat" property is "repeat".

### repeating-radial-gradient

| property          | syntax              | default                | printed     |
| ----------------- | ------------------- | ---------------------- | ----------- |
| bounds            | `<rect>`            | 50                     | always      |
|                   |                     |                        |             |
| center            | `<point>`           | 25 25                  | never       |
| hradius           | `<number>`          | 25                     | never       |
| vradius           | `<number>`          | 25                     | never       |
|                   |                     |                        |             |
| start             | `<point>? <number>` | 25 25 0                | always      |
| end               | `<point>? <number>` | 25 25 25               | always      |
| aspect-ratio      | `<number>`          | 1                      | non-default |
|                   |                     |                        |             |
| stops             | `<color-stops>`     | 0 #AF0, 1 #F0C         | always      |
| interpolation     | `<color-state>`     | srgb                   | non-default |
| hue-interpolation | `<hue-interp>`      | shorter                | non-default |
| premultiplied     | `<boolean>`         | true                   | non-default |

Creates a repeating radial gradient.

See the `radial-gradient` documentation for details about the properties.

This node is deprecated. It is equal to using a radial-gradient, the only
difference is that the default value for the "repeat" property is "repeat".

### rounded-clip

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| clip     | `<rounded-rect>` | 50                     | always      |
| snap     | `<snap>`         | none                   | non-default |

Creates a node like `gsk_rounded_clip_node_new()` with the given properties.

### shadow

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| shadows  | `<shadow>`       | black 1 1              | always      |

Creates a node like `gsk_shadow_node_new()` with the given properties.

### stroke

| property    | syntax             | default           | printed     |
| ----------- | ------------------ | ----------------- | ----------- |
| child       | `<node>`           | *see below*       | always      |
| path        | `<path>`           | ""                | always      |
| line-width  | `<number>`         | 0                 | non-default |
| line-cap    | `<line-cap>`       | butt              | always      |
| line-join   | `<line-join>`      | miter             | always      |
| miter-limit | `<number>`         | 4                 | non-default |
| dash        | `<number>{+}|none` | none              | non-default |
| dash-offset | `<number>`         | 0                 | non-default |

Creates a node like `gsk_stroke_node_new()` with the given properties.

The default child node is the default color node, but created with the
stroke bounds of the path.

Possible values for the line-cap property are:

    line-cap: butt | round | square

Possible values for the line-join property are:

    line-join: miter | round | bevel

### text

| property     | syntax              | default             | printed     |
| ------------ | ------------------- | ------------------- | ----------- |
| color        | `<color>`           | black               | non-default |
| font         | `<string>` `<url>`? | "Cantarell 15px"    | always      |
| glyphs       | `<glyphs>`          | "Hello"             | always      |
| offset       | `<point>`           | 0 0                 | non-default |
| hint-style   | `<hint-style>`      | slight              | non-default |
| antialias    | `<antialias>`       | gray                | non-default |
| hint-metrics | `<hint-metrics>`    | off                 | non-default |

Creates a node like `gsk_text_node_new()` with the given properties.

If a url is specified for the font, it must point to a font file for the
font that is specified in the string. It can be either a data url containing
a base64-encoded font file, or a regular url that points to a font file.

Glyphs can be specified as an ASCII string, or as a comma-separated list of
their glyph IDs. Optionally, the advance width, x and y offsets and flags can
be specified as well, like this: 40 10 0 0 color.

If the given font does not exist or the given glyphs are invalid for the given
font, an error node will be returned.

Possible values for the hint-style property are:

    hint-style: none | slight | full

Possible value for the antialias property are:

    antialias:  none | gray

Possible value for hint-metrics are:

    hint-metrics:  on | off

### texture

| property | syntax              | default                | printed     |
| -------- | ------------------- | ---------------------- | ----------- |
| bounds   | `<rect>`            | 50                     | always      |
| snap     | `<snap>`            | none                   | non-default |
| texture  | `<string>`?`<url>`? | *see below*            | always      |

Creates a node like `gsk_texture_node_new()` with the given properties.

If a string is specified for the texture, it will be used as a name for the text.
Textures can be reused by specifying the name of a previously used texture. In
that case, the url can be omitted.

The default texture is a 10x10 checkerboard with the top left and bottom right
5x5 being in the color #FF00CC and the other part being transparent. A possible
representation for this texture is `url("data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAoAAAAKCAYAAACNMs+9AAAABmJLR0QA/wD/AP+gvaeTAAAAKUlEQVQYlWP8z3DmPwMaYGQwYUQXY0IXwAUGUCGGoxkYGBiweXAoeAYAz44F3e3U1xUAAAAASUVORK5CYII=")
`.

### texture-scale

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| bounds   | `<rect>`         | 50                     | always      |
| snap     | `<snap>`         | none                   | non-default |
| texture  | `<url>`          | *see below*            | always      |
| filter   | `filter`         | linear                 | non-default |

Creates a node like `gsk_texture_scale_node_new()` with the given properties.

The default texture is a 10x10 checkerboard, just like for texture.

Possible values for the filter property are:

    filter: linear | nearest | trilinear | bicubic

### transform

| property | syntax           | default                | printed     |
| -------- | ---------------- | ---------------------- | ----------- |
| child    | `<node>`         | color { }              | always      |
| transform| `<transform>`    | none                   | non-default |

Creates a node like `gsk_transform_node_new()` with the given properties.

### turbulence

| property          | syntax               | default         | printed     |
| ----------------- | -------------------- | --------------- | ----------- |
| bounds            | `<rect>`             | 50              | always      |
| snap              | `<snap>`             | none            | non-default |
| color-state       | `<color-state>`      | srgb            | non-default |
| frequency         | `<number>{1,2}`      | 0 0             | always      |
| octaves           | `<integer>`          | 1               | non-default |
| seed              | `<integer>`          | 0               | non-default |
| noise-type        | `<noise-type>`       | turbulence      | non-default |
| stitch-tiles      | `<boolean>`          | false           | non-default |

Creates a new turbulence node, with an effect as described in the CSS
[filter effects spec](https://www.w3.org/TR/filter-effects-1/#feTurbulenceElement).

Possible values for the noise-type property are:

    noise-type: fractal-noise | turbulence

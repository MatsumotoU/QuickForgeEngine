"""@brief 既存の画像とUVを使う1ピクセル描画ツール"""

import math
import bpy
from bpy_extras import view3d_utils
from mathutils import Vector, geometry
from mathutils.bvhtree import BVHTree

bl_info = {
    "name": "One Dot",
    "author": "Codex",
    "version": (1, 0, 0),
    "blender": (4, 5, 2),
    "category": "Paint",
    "location": "3D View / Image Editor > Sidebar > One Dot",
    "description": "既存のテクスチャに1ピクセルずつ描画",
}


def pixel_index(image, uv, repeat=False):
    """@brief 画像外のクリックを除外し繰り返しUVだけを折り返す"""
    w, h = image.size
    x, y = math.floor(uv[0] * w), math.floor(uv[1] * h)
    if repeat:
        x, y = x % w, y % h
    if 0 <= x < w and 0 <= y < h:
        return 4 * (y * w + x)


def check_image(image):
    """@brief 専用の管理データや複数バッファを持つ画像の不整合を防ぐ"""
    if not image or image.source not in {'FILE', 'GENERATED'} or image.library:
        raise ValueError("通常の画像ファイルか生成画像を選択してください")
    if 'dl_map' in image or image.is_multiview or image.is_float or image.channels != 4 or not all(image.size):
        raise ValueError("通常の8ビットカラー画像を使用してください (DotLock画像は対象外)")


def mesh_target(context):
    """@brief 現在のペイントスロットに対応する面とループUVを保持する"""
    obj = context.active_object
    if not obj or obj.type != 'MESH' or context.mode != 'PAINT_TEXTURE':
        raise ValueError("メッシュを選びテクスチャペイントモードにしてください")
    paint = context.tool_settings.image_paint
    mesh = obj.evaluated_get(context.evaluated_depsgraph_get()).data
    uv_name = ''
    material_index = None
    repeat = True
    if paint.mode == 'IMAGE':
        image = paint.canvas
    else:
        mat = obj.active_material
        if not mat or not mat.texture_paint_images:
            raise ValueError("ペイント先の画像スロットを選択してください")
        material_index = obj.active_material_index
        slot = mat.paint_active_slot
        image = mat.texture_paint_images[slot]
        uv_name = mat.texture_paint_slots[slot].uv_layer
        # スロットの名前は画像名なのでノード名と一致するとは限らない
        nodes = [n for n in mat.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image == image]
        if len(nodes) != 1:
            raise ValueError("対象画像のノードを特定できません")
        node = nodes[0]
        repeat = node.extension == 'REPEAT'
        if node.projection != 'FLAT' or node.extension not in {'REPEAT', 'CLIP', 'EXTEND'}:
            raise ValueError("通常のフラット投影を使用してください")
        if node.inputs[0].is_linked:
            link = node.inputs[0].links[0]
            if link.from_node.type == 'UVMAP':
                uv_name = link.from_node.uv_map
            elif link.from_node.type != 'TEX_COORD' or link.from_socket.identifier != 'UV':
                raise ValueError("変換を挟まない通常のUV投影を使用してください")
        if not uv_name:
            uv_name = next((u.name for u in mesh.uv_layers if u.active_render), '')
    check_image(image)
    layer = mesh.uv_layers.get(uv_name) if uv_name else mesh.uv_layers.active
    if not layer:
        raise ValueError("UVマップがありません")
    vertices = [obj.matrix_world @ v.co for v in mesh.vertices]
    faces, maps = [], []
    for tri in mesh.loop_triangles:
        poly = mesh.polygons[tri.polygon_index]
        if poly.hide:
            continue
        faces.append(tuple(tri.vertices))
        # 対象外の手前の面も遮蔽物として残す
        if ((material_index is not None and tri.material_index != material_index)
                or (mesh.use_paint_mask and not poly.select)):
            maps.append(None)
        else:
            maps.append(tuple(Vector((*layer.uv[i].vector, 0)) for i in tri.loops))
    if not faces:
        raise ValueError("表示中の面がありません")
    tree = BVHTree.FromPolygons(vertices, faces, all_triangles=True)

    def hit(origin, direction):
        """@brief 交点の重心座標からUVシーム両側の描画先を区別する"""
        point, _, index, _ = tree.ray_cast(origin, direction)
        if index is not None and maps[index]:
            uv = geometry.barycentric_transform(point, *(vertices[i] for i in faces[index]), *maps[index])
            return pixel_index(image, uv, repeat)

    return image, hit


def put(image, index, rgba):
    """@brief 画像全体の再代入を避けて該当画素のみ更新する"""
    image.pixels[index:index + 4] = rgba
    image.update()


class ONEDOT_OT_draw(bpy.types.Operator):
    """@brief 描画中だけキー入力を受け取り画素単位の取り消しを管理する"""
    bl_idname = "paint.one_dot"
    bl_label = "1ドット描画を開始"
    bl_description = "左クリックで1画素を置きます (アクティブメッシュのみ)"

    def invoke(self, context, event):
        """@brief サイドバーから開始しても描画領域を基準にする"""
        self.area = context.area
        self.region = next(r for r in self.area.regions if r.type == 'WINDOW')
        self.hit = None
        try:
            if self.area.type == 'IMAGE_EDITOR':
                self.image = context.space_data.image
                check_image(self.image)
            else:
                self.image, self.hit = mesh_target(context)
        except ValueError as exc:
            self.report({'WARNING'}, str(exc))
            return {'CANCELLED'}
        self.history = []
        self.dimensions = tuple(self.image.size)
        self.area.header_text_set(f"One Dot  [{self.image.name}]   左クリック 描画    Shift+左 色取得    Ctrl+Z 戻す    Enter/右 終了    Esc 全取消")
        context.window_manager.modal_handler_add(self)
        return {'RUNNING_MODAL'}

    def modal(self, context, event):
        """@brief クリック時だけ着色しドラッグによる隣接画素の変更を防ぐ"""
        if event.type in {'MIDDLEMOUSE', 'WHEELUPMOUSE', 'WHEELDOWNMOUSE'}:
            return {'PASS_THROUGH'}
        if event.value != 'PRESS':
            return {'RUNNING_MODAL'}
        if tuple(self.image.size) != self.dimensions or event.type in {'RET', 'NUMPAD_ENTER', 'RIGHTMOUSE'}:
            self.area.header_text_set(None)
            return {'FINISHED'}
        if event.type == 'ESC' or (event.ctrl and event.type == 'Z'):
            while self.history:
                index, old = self.history.pop()
                self.image.pixels[index:index + 4] = old
                if event.type != 'ESC':
                    break
            self.image.update()
            self.area.tag_redraw()
            if event.type == 'ESC':
                self.area.header_text_set(None)
                return {'CANCELLED'}
        elif event.type == 'LEFTMOUSE':
            r = self.region
            x, y = event.mouse_x - r.x, event.mouse_y - r.y
            if not (0 <= x < r.width and 0 <= y < r.height):
                return {'RUNNING_MODAL'}
            if self.hit:
                rv = self.area.spaces.active.region_3d
                index = self.hit(view3d_utils.region_2d_to_origin_3d(r, rv, (x, y)),
                                 view3d_utils.region_2d_to_vector_3d(r, rv, (x, y)))
            else:
                index = pixel_index(self.image, r.view2d.region_to_view(x, y))
            if index is not None:
                old = tuple(self.image.pixels[index:index + 4])
                wm = context.window_manager
                if event.shift:
                    wm.one_dot_color = old[:3]
                else:
                    self.history.append((index, old))
                    put(self.image, index, (*wm.one_dot_color, 1.0))
                self.area.tag_redraw()
        return {'RUNNING_MODAL'}


class OneDotPanel:
    """@brief 画像と3Dビューで操作方法を共通化する"""
    bl_category = "One Dot"
    bl_label = "One Dot"
    bl_region_type = 'UI'

    def draw(self, context):
        """@brief 既存のブラシ色や設定は変更しない"""
        ui = self.layout
        ui.prop(context.window_manager, "one_dot_color", text="描画色")
        ui.operator("paint.one_dot")
        ui.label(text="左クリックで1画素 / Shiftで色取得")
        ui.label(text="Ctrl+Z で戻す / Esc で全取消")
        ui.label(text="右クリックか Enter で確定")
        ui.label(text="確定後は画像を保存してください")


class IMAGE_PT_one_dot(OneDotPanel, bpy.types.Panel):
    """@brief 画像を直接編集するためのパネル"""
    bl_space_type = 'IMAGE_EDITOR'


class VIEW3D_PT_one_dot(OneDotPanel, bpy.types.Panel):
    """@brief UV展開済みモデルを対象にするパネル"""
    bl_space_type = 'VIEW_3D'


classes = (ONEDOT_OT_draw, IMAGE_PT_one_dot, VIEW3D_PT_one_dot)


def register():
    """@brief シーンに追加データを残さずに描画色を共有する"""
    bpy.types.WindowManager.one_dot_color = bpy.props.FloatVectorProperty(
        subtype='COLOR_GAMMA', size=3, min=0, max=1, default=(1, 1, 1))
    for cls in classes:
        bpy.utils.register_class(cls)


def unregister():
    """@brief 無効化時に両エディターのパネルを解除する"""
    for cls in reversed(classes):
        bpy.utils.unregister_class(cls)
    del bpy.types.WindowManager.one_dot_color

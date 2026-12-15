import bpy,os,json
rows=[]
for f in ['obj','ply','stl']:
 bpy.ops.wm.read_factory_settings(use_empty=True)
 getattr(bpy.ops.wm,f+'_import')(filepath=os.path.abspath('surface.'+f))
 m=bpy.context.object.data
 rows.append([f.upper(),len(m.vertices),len(m.polygons),m.validate()])
 print(rows[-1])
json.dump(rows,open('check.json','w'))

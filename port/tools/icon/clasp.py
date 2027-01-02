# Run by make.py: blender -b -P clasp.py -- <front colour> <back colour> <out.png> <size> <samples> [small] [tilt=6] [turn=-10] [hands=1] [grips=1] [bare] [front=gilded] [back=black] [pass=lines]
# bare: without the weapons (weapons.py), for the tiniest icons
# Painted as the game's own art is: soft airbrushed metal that falls off to black, olive gold, green and purple light from the sides. pass=lines: only the shapes, for the ink lines (paint.py)
# Two of the pointer's gauntlets (gen_cursor_art.py) clasping hands: the front one gilded, the one behind it blackened, each in a player's colour
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
a = sys.argv[sys.argv.index('--') + 1:]
P = os.path.join(HERE, '..', 'gen_cursor_art.py')
src = open(P, encoding='utf-8').read()
at = src.index
setup, back, lights = src[at('import bpy, math, random'):at('# --- pointing finger')], src[at('# --- back of the hand'):at('# --- pose:')], src[at('def area('):]
opt = dict(x.split('=') for x in a[5:] if '=' in x)
sys.argv = [P, 'gilded', a[0]] + a[2:]
G = {'__name__': '__main__', 'sys': sys}
exec(compile(setup + r'''
COLOURS={'steel':(.36,.40,.46),'yellow':(1.,.52,.02),'blue':(.012,.10,.95),'red':(.80,.010,.008),'green':(.012,.45,.05)}
def paint(name,base,rough=.38,metal=.45,low=.10,fade=0):
    """airbrushed metal; fade: a cuff that goes from dark at the wrist to bright at the end, as the letters of the game's name do"""
    m=bpy.data.materials.new(name); m.use_nodes=True; n=m.node_tree.nodes; l=m.node_tree.links; b=n['Principled BSDF']
    b.inputs['Metallic'].default_value=metal; b.inputs['Roughness'].default_value=rough
    ao=n.new('ShaderNodeAmbientOcclusion'); ao.inputs['Distance'].default_value=.30; ao.samples=8
    r=n.new('ShaderNodeValToRGB'); r.color_ramp.elements[0].position=.25; r.color_ramp.elements[1].position=.92
    r.color_ramp.elements[0].color=(*[c*low for c in base],1); r.color_ramp.elements[1].color=(*base,1); l.new(ao.outputs['AO'],r.inputs[0]); out=r.outputs[0]
    tn=n.new('ShaderNodeTexCoord'); no=n.new('ShaderNodeTexNoise'); no.inputs['Scale'].default_value=2.6; no.inputs['Detail'].default_value=5; no.inputs['Roughness'].default_value=.62; l.new(tn.outputs['Object'],no.inputs['Vector'])
    nr=n.new('ShaderNodeMapRange'); nr.inputs[1].default_value=.36; nr.inputs[2].default_value=.62; nr.inputs[3].default_value=.50; nr.inputs[4].default_value=1.12; l.new(no.outputs[0],nr.inputs[0])       # brushed on unevenly
    mn=n.new('ShaderNodeMix'); mn.data_type='RGBA'; mn.blend_type='MULTIPLY'; mn.inputs[0].default_value=1; l.new(out,mn.inputs[6]); l.new(nr.outputs[0],mn.inputs[7]); out=mn.outputs[2]
    lw=n.new('ShaderNodeLayerWeight'); lw.inputs['Blend'].default_value=.45; f=n.new('ShaderNodeMapRange'); f.inputs[1].default_value=.10; f.inputs[2].default_value=.85; f.inputs[3].default_value=1; f.inputs[4].default_value=.16; l.new(lw.outputs['Facing'],f.inputs[0])
    mf=n.new('ShaderNodeMix'); mf.data_type='RGBA'; mf.blend_type='MULTIPLY'; mf.inputs[0].default_value=1; l.new(out,mf.inputs[6]); l.new(f.outputs[0],mf.inputs[7]); out=mf.outputs[2]
    if fade:
        tc=n.new('ShaderNodeTexCoord'); x=n.new('ShaderNodeSeparateXYZ'); l.new(tc.outputs['Object'],x.inputs[0])
        g=n.new('ShaderNodeMapRange'); g.inputs[1].default_value=1.02; g.inputs[2].default_value=2.0; g.inputs[3].default_value=.015; g.inputs[4].default_value=1.1; l.new(x.outputs[0],g.inputs[0])
        mx=n.new('ShaderNodeMix'); mx.data_type='RGBA'; mx.blend_type='MULTIPLY'; mx.inputs[0].default_value=1; l.new(out,mx.inputs[6]); l.new(g.outputs[0],mx.inputs[7]); out=mx.outputs[2]
    l.new(out,b.inputs['Base Color']); return m
PAINT={'steel':(.50,.62,.57),'yellow':(.95,.62,.02),'blue':(.01,.06,.95),'red':(.85,.012,.01),'green':(.01,.42,.03),'teal':(.0,.40,.36),'purple':(.30,.012,.36),'orange':(.95,.13,.008),'white':(.86,.88,.84)}
steel=paint('steel',PAINT['steel'],.43,.80); gold=paint('gold',(.78,.52,.07),.40,.75,.06); black=paint('black',(.066,.077,.086),.44,.6)
leather=paint('leather',(.05,.03,.02),.7,0); dark=paint('dark',(.012,.012,.016),.6,0)
hero=paint('hero',PAINT[COL],.44,.45); heroc=paint('heroc',PAINT[COL],.44,.45,fade=1); hero2=paint('hero2',PAINT[BACK],.44,.45)
hero2c=paint('hero2c',PAINT[BACK],.44,.45,fade=1); bronze=paint('bronze',(.50,.21,.07),.45,.75,.06); fullgold=paint('fullgold',(.86,.58,.09),.42,.78,.05); worn=paint('worn',(.36,.40,.40),.50,.75,.06)
def style(name,h,hc):    # plate, edge, cuff panel, cuff band, rope, rivets, bands on the back of the hand
    return {'gilded':(steel,gold,hc,gold,gold,gold,h),'black':(black,h,black,h,steel,steel,h),'enamel':(h,gold,hc,gold,gold,gold,gold),'darkenamel':(h,black,black,h,steel,steel,black),
            'gold':(fullgold,steel,hc,steel,steel,steel,h),'blackgold':(black,gold,hc,gold,gold,gold,h),'blackcuff':(black,h,hc,steel,steel,steel,h),'bronze':(bronze,black,hc,bronze,gold,gold,h),'plain':(worn,worn,hc,worn,steel,steel,h),'plainblack':(black,black,hc,black,steel,steel,h)}[name]
PLATE,EDGE,PANEL,CBAND,ROPE,RIVET,HBAND=style(FRONT,hero,heroc)
C,CN=.16,-1.02            # where the other hand is: (f,s,n) of one hand is (C-s,C-f,CN-n) of the other
HO=lambda f,s,n: H(C-s,C-f,CN-n)
'''.replace('BACK', repr(a[1])).replace('FRONT', repr(opt.get('front', 'gilded'))), P, 'exec'), G)
FINGERS = '''
for i,(s,f,k) in enumerate(((-.74,.50,.97),(-.25,.60,1.04),(.25,.55,1.0),(.72,.40,.90))):
    a=H(f,s,-.08); d1=(F*.95-N*.32).normalized(); d2=(F*.06-N*1.0).normalized(); d3=(-F*.90-N*.42).normalized()
    up=lambda d:(F*(-d.dot(N))+N*d.dot(F))
    b=a+d1*(.86*k); c=b+d2*(.86*k)
    bar(a,b,.20*k,.20*k,leather); bar(b,c,.20*k,.19*k,leather); bar(c,c+d3*(.36*k),.18*k,.13*k,leather)
    ell(b,(.256*k,)*3,PLATE); ell(c,(.246*k,)*3,PLATE)                    # no holes where a finger bends
    fplate(c-d3*(.02*k),d3,up(d3),.60*k,.238*k,.06,tip=True,arc=150,rv=False)
    e=(d2+d3).normalized(); fplate(c-d2*(.16*k),e,up(e),.32*k,.254*k,.246*k,rv=False,scoop=.04,lip=.010)
    fplate(b+d2*(.12*k),d2,up(d2),.62*k,.258*k,.248*k,rv=False,lip=.010)
    e=(d1+d2).normalized(); fplate(b-d1*(.16*k),e,up(e),.36*k,.274*k,.262*k,rv=False,scoop=.04,lip=.012)
    fplate(a+d1*(.30*k),d1,up(d1),.48*k,.268*k,.262*k,lip=.018)
    fplate(a+d1*(.02*k),d1,up(d1),.36*k,.250*k,.262*k,rv=False)
'''
# the blackened hand's thumb comes round the front hand's last finger and lies over its knuckles; the front hand's own is hidden behind
THUMB = '''
p=[HO(1.00,1.06,-.45),HO(.95,1.08,.06),HO(.80,.72,.47),HO(.64,.22,.61)]
out=HO(0,0,1)-HO(0,0,0); side=HO(0,1,0)-HO(0,0,0)
bar(p[0],p[1],.20,.24,leather); bar(p[1],p[2],.23,.21,leather); bar(p[2],p[3],.20,.16,leather)
ell(p[1],(.262,)*3,PLATE); ell(p[2],(.244,)*3,PLATE)
d=(p[1]-p[0]).normalized(); fplate(p[0],d,side,.50,.258,.266,rv=False,arc=178,lip=.012)
d=(p[2]-p[1]).normalized(); fplate(p[1]-d*.02,d,out+side*.6,(p[2]-p[1]).length*.98,.276,.262,arc=165,lip=.014,rv=False)
d=(p[3]-p[2]).normalized(); fplate(p[2]-d*.02,d,out+side*.2,(p[3]-p[2]).length+.18,.262,.06,tip=True,arc=165,rv=False)
'''
LIGHT = '''
def area(loc,size,e,col,sy=None):
    l=bpy.data.lights.new('l','AREA'); l.size=size; l.energy=e; l.color=col
    if sy: l.shape='RECTANGLE'; l.size_y=sy
    o=bpy.data.objects.new('l',l); o.location=loc; sc.collection.objects.link(o); o.rotation_euler=(-V(loc)).to_track_quat('-Z','Y').to_euler()
area((-3.5,5.5,5.5),1.4,430,(.96,1,.92))                  # the key, from above and the left
area((-7,1,-.5),2.0,260,(.12,1,.25),4)                    # green from the left, purple from the right and below
area((6.5,-1.5,-.8),2.0,430,(.48,.05,1),5); area((0,-7,-1),2.0,90,(.45,.05,1),4)
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; n=w.node_tree.nodes; l=w.node_tree.links        # what the metal mirrors: a pale sky, a black horizon, purple below
tc=n.new('ShaderNodeTexCoord'); x=n.new('ShaderNodeSeparateXYZ'); m=n.new('ShaderNodeMapRange'); m.inputs[1].default_value=-1; r=n.new('ShaderNodeValToRGB'); e=r.color_ramp.elements
e[0].position=0; e[0].color=(.10,.02,.24,1); e[1].position=1; e[1].color=(.20,.27,.28,1)
for p,c in ((.36,(.10,.05,.20,1)),(.47,(.006,.006,.012,1)),(.53,(.07,.10,.095,1)),(.64,(.30,.40,.36,1)),(.76,(1.0,1.12,1.0,1)),(.86,(.42,.52,.48,1))): q=e.new(p); q.color=c
l.new(tc.outputs['Generated'],x.inputs[0]); l.new(x.outputs[1],m.inputs[0]); l.new(m.outputs[0],r.inputs[0]); l.new(r.outputs[0],n['Background'].inputs['Color']); n['Background'].inputs['Strength'].default_value=.85
sc.render.engine='CYCLES'; sc.cycles.samples=SAM; sc.cycles.use_denoising=True; sc.cycles.max_bounces=3; sc.render.film_transparent=True
if LINES:
    sc.cycles.use_denoising=False
    for k,m in enumerate(bpy.data.materials):
        n=m.node_tree.nodes; l=m.node_tree.links; n.clear(); g=n.new('ShaderNodeNewGeometry'); a=n.new('ShaderNodeVectorMath'); a.operation='MULTIPLY_ADD'
        a.inputs[1].default_value=(.35,.35,.35); a.inputs[2].default_value=(.4+.02*(k%7),.4+.03*(k%5),.4+.04*(k%3)); e=n.new('ShaderNodeEmission'); o=n.new('ShaderNodeOutputMaterial')
        l.new(g.outputs['Normal'],a.inputs[0]); l.new(a.outputs[0],e.inputs[0]); l.new(e.outputs[0],o.inputs[0])
sc.render.resolution_x=sc.render.resolution_y=RES; sc.view_settings.view_transform='Raw' if LINES else 'Standard'
sc.render.image_settings.file_format='PNG'; sc.render.image_settings.color_mode='RGBA'; sc.render.filepath=OUT; bpy.ops.render.render(write_still=True)
'''.replace('LINES', str(opt.get('pass') == 'lines'))
def hand(code): exec(compile('if SMALL: EDGE,HBAND,rivet=PLATE,PLATE,lambda *a,**k:None\n' + FINGERS + code + back, P, 'exec'), G)
hand('')
exec('''front=root
root=bpy.data.objects.new('root2',None); sc.collection.objects.link(root)
PLATE,EDGE,PANEL,CBAND,ROPE,RIVET,HBAND=style(%r,hero2,hero2c)''' % opt.get('back', 'black'), G)
hand(THUMB)
exec(compile('''
bpy.context.view_layer.update()
frame=Matrix((F,S,N)).transposed(); swap=Matrix(((0,-1,0),(-1,0,0),(0,0,-1)))
root.matrix_world=Matrix.Translation(H(C,C,CN))@(frame@swap@frame.transposed()).to_4x4()
top=bpy.data.objects.new('top',None); sc.collection.objects.link(top); root.parent=top; front.parent=top
q=math.sqrt(.5); see=Matrix(((-q,-q,0),(q,-q,0),(0,0,1)))      # fingers up and left, the back of the hand to us
top.matrix_world=Matrix.Rotation(math.radians(%s),4,'X')@Matrix.Rotation(math.radians(%s),4,'Y')@(see@frame.transposed()).to_4x4()@Matrix.Translation(-H(-.48,.62,CN/2))
bpy.context.view_layer.update()
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(cam); cam.data.type='ORTHO'; cam.data.clip_end=200; cam.data.ortho_scale=8.8; cam.location=(0,.80,14); sc.camera=cam
%s
''' % (opt.get('tilt', 6), opt.get('turn', -10), 'O=%r\n' % opt + open(os.path.join(HERE, 'weapons.py'), encoding='utf-8').read() if 'bare' not in a else '') + LIGHT, P, 'exec'), G)

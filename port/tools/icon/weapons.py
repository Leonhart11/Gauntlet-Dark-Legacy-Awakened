# The three weapons behind the hands, our own models after the ones the heroes carry: the Valkyrie's sword, the Warrior's double axe, the Knight's morningstar.
# Run inside clasp.py. Each stands along Y with the grip down, is made of steel, gold, black, wood and leather, then leans to its place.
BIG=1.3 if SMALL else 1.0
GRIPS=int(O.get('grips',1)) and not SMALL; HANDS=float(O.get('hands',1))      # the options
DIM=.36 if not SMALL else .48                             # darker than the hands, so the hands stand out
wp=lambda name,c,*a: paint('w_'+name,tuple(x*DIM for x in c),*a)
wood=wp('wood',(.30,.085,.025),.5,.05,.05); slate=wp('slate',(.05,.085,.13),.55,.1,.05); tan=wp('tan',(.50,.27,.09),.6,.0,.05); gem=wp('gem',(.02,.10,1.),.2,.2,.3)
blade=wp('blade',(.62,.76,.70),.30,.92,.25); flat=wp('flat',(.26,.34,.33),.36,.9,.12); gold=wp('gold',(.78,.52,.07),.34,.8,.06); black=wp('black',(.060,.070,.078),.36,.7)
def mesh(vs,fs,mats,ids=None,smooth=30):
    me=bpy.data.meshes.new('w'); me.from_pydata([tuple(v) for v in vs],[],fs); me.update()
    for m in mats: me.materials.append(m)
    if ids:
        for p,k in zip(me.polygons,ids): p.material_index=k
    me.shade_smooth(); o=bpy.data.objects.new('w',me); sc.collection.objects.link(o); o.parent=root
    e=o.modifiers.new('e','EDGE_SPLIT'); e.split_angle=math.radians(smooth); return o
def turned(prof,m,at=(0,0,0),along=(0,1,0),n=40,smooth=30):
    """a turned piece: (how far along, radius) pairs"""
    q=V(along).normalized().to_track_quat('Y','Z') if V(along).normalized()!=V((0,1,0)) else Matrix.Identity(3).to_quaternion(); at=V(at)
    vs=[at+q@V((r*math.cos(2*math.pi*i/n),y,r*math.sin(2*math.pi*i/n))) for y,r in prof for i in range(n)]
    fs=[(j*n+i,(j+1)*n+i,(j+1)*n+(i+1)%n,j*n+(i+1)%n) for j in range(len(prof)-1) for i in range(n)]
    return mesh(vs,fs,[m],smooth=smooth)
def ring(y,r,h,m): turned([(y-h,r*.9),(y-h*.7,r),(y+h*.7,r),(y+h,r*.9)],m,smooth=70)
def ball(p,r,m,s=(1,1,1)): turned([(-math.cos(math.pi*k/24)*r*s[1],max(.0005,math.sin(math.pi*k/24)*r*s[0])) for k in range(25)],m,at=p,smooth=80)
def wrap(y0,y1,r,m,step=.17):
    """leather wound round a grip, each turn a little over the next"""
    k=max(2,round((y1-y0)/step)); h=(y1-y0)/k; prof=[]
    for i in range(k): prof+=[(y0+i*h,r*.90),(y0+i*h+h*.12,r*1.03),(y0+i*h+h*.55,r*1.05),(y0+(i+1)*h-.004,r*.93)]
    o=turned(prof,m,smooth=50)
    for v in o.data.vertices: v.co.y+=.045*math.atan2(v.co.z,v.co.x)/math.pi*1.6*(1 if v.co.y<y1-.05 and v.co.y>y0+.05 else 0)
def swept(path,m,flat_=.75):
    """a horn: (x, y, radius) along a bent line, a little flat"""
    P=[V((x,y,0)) for x,y,r in path]; n=14; vs=[]
    for i,(x,y,r) in enumerate(path):
        d=(P[min(i+1,len(P)-1)]-P[max(i-1,0)]).normalized(); s=V((-d.y,d.x,0))
        vs+=[P[i]+s*(r*math.cos(2*math.pi*k/n))+V((0,0,1))*(r*flat_*math.sin(2*math.pi*k/n)) for k in range(n)]
    mesh(vs,[(j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i) for j in range(len(path)-1) for i in range(n)],[m],smooth=60)
def place(angle,z,spin=0,x=0,y=0):
    root.matrix_world=Matrix.Translation((x,y,z))@Matrix.Rotation(math.radians(angle),4,'Z')@Matrix.Rotation(math.radians(spin),4,'Y')
def new(name):
    r=bpy.data.objects.new(name,None); sc.collection.objects.link(r); return r

# --- the sword: a broad straight blade with a raised rib, a guard with upturned horns, a dark wound grip, a pointed pommel
root=new('sword'); G0,TIP=-2.04,4.50; W=.43*(1.25 if SMALL else 1)
sec=[(-1,0),(-.60,.085),(-.24,.105),(-.15,.175),(0,.20),(.15,.175),(.24,.105),(.60,.085),(1,0),(0,-.15)]
ys=[(G0+.10,.90),(G0+.35,1.0),(G0+1.2,.97),(2.2,.86),(TIP-.95,.82),(TIP-.72,.74),(TIP-.45,.52),(TIP-.20,.25),(TIP,.004)]; k=len(sec); vs=[]
for y,w in ys: vs+=[(x*W*w,y,z*min(1,w*1.4)) for x,z in sec]
fs=[(j*k+i,j*k+(i+1)%k,(j+1)*k+(i+1)%k,(j+1)*k+i) for j in range(len(ys)-1) for i in range(k)]
mesh(vs,fs,[blade,flat,gold],[[0,1,2,0,0,2,1,0,0,0][i] if not SMALL else [0,0,1,0,0,1,0,0,0,0][i] for j in range(len(ys)-1) for i in range(k)],smooth=12)
for s in (-1,1): swept([(0,G0,.17*BIG),(s*.32,G0-.03,.165*BIG),(s*.62,G0+.03,.15*BIG),(s*.84,G0+.19,.12*BIG),(s*.97,G0+.42,.075*BIG),(s*1.02,G0+.68,.004)],gold)
turned([(-.16,.004),(-.12,.14),(0,.24*BIG),(.12,.14),(.16,.004)],gold,at=(0,G0+.02,.12),along=(0,0,1),n=4,smooth=5)
ball((0,G0+.02,.27),.085,gem)
ring(G0-.20,.150*BIG,.05,gold); wrap(G0-.86,G0-.24,.118*BIG,slate,.115); ring(G0-.90,.150*BIG,.05,gold)
turned([(G0-1.34,.004),(G0-1.12,.20*BIG),(G0-1.02,.21*BIG),(G0-.94,.12)],gold,n=8,smooth=20)
place(47,-2.0,-9,-.02,-.12)

# --- the axe: two crescents with bright edges on dark plates trimmed in gold, a spike on top, a wooden haft with a wound grip
root=new('axe'); AY=3.52
def side(s):
    nu,nv=40,30
    def pt(u,v):
        h=.40-.10*math.sin(min(1,v/.45)*math.pi)*(1 if v<.45 else 0)+.80*max(0,(v-.22)/.78)**1.9
        x=.12+1.22*v-.42*v*v*u*u; y=u*h+.05*v*u*u*u
        t=.15*(1-v)+.085*v if v<.74 else .098*(1-v)/.26+.002
        t*=1-.75*max(0,abs(u)-.88)/.12
        return V((s*x,AY+y,t))
    us=[-1+2*i/nu for i in range(nu+1)]; vs=[]; rows=[j/nv for j in range(nv+1)]
    for back in (1,-1): vs+=[V((p.x,p.y,p.z*back)) for v in rows for p in (pt(u,v) for u in us)]
    w=nu+1; n0=w*(nv+1); fs=[]; ids=[]
    for b in (0,n0):
        for j in range(nv):
            for i in range(nu):
                fs.append((b+j*w+i,b+j*w+i+1,b+j*w+w+i+1,b+j*w+w+i)); v=(j+.5)/nv; u=abs((i+.5)/nu*2-1)
                ids.append(2 if v>.74 else 1 if v>.66 or u>.84 else 0)
    o=mesh(vs,fs,[black if not SMALL else flat,gold,blade],ids,smooth=25)
    bpy.context.view_layer.objects.active=o; o.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(); bpy.ops.object.mode_set(mode='OBJECT'); o.select_set(False)
    if not SMALL:
        for y,l in ((.20,.27),(0,.34),(-.20,.27)): turned([(-l,.003),(-l*.4,.045),(l*.2,.055),(l,.003)],blade,at=(s*.60,AY+y,.115),along=(1,s*y*.9,0),n=12,smooth=60)      # the claw marks
side(1); side(-1)
turned([(AY-.62,.17),(AY-.58,.205),(AY+.52,.205),(AY+.58,.17)],flat,n=8,smooth=20)
for y in (-.55,0,.47): ring(AY+y,.235*BIG,.065,gold)
turned([(AY+.56,.19*BIG),(AY+.66,.165*BIG),(AY+1.30,.003)],blade,n=8,smooth=12)
turned([(-2.6,.125*BIG),(AY-.6,.125*BIG)],wood); wrap(-2.42,-1.35,.150*BIG,tan,.15); ring(-1.32,.175*BIG,.05,gold); ring(-2.46,.18*BIG,.06,gold)
turned([(-3.10,.003),(-2.56,.165*BIG),(-2.5,.10)],flat,n=8,smooth=12)
place(0,-3.0,10)

# --- the morningstar: a dark iron ball with long steel spikes, a collar with blue stones, a wound grip
root=new('star'); BY,R=3.36,.66*(1.08 if SMALL else 1)
turned([(-math.cos(math.pi*k/24)*R,max(.0005,math.sin(math.pi*k/24)*R)) for k in range(25)],black if not SMALL else flat,at=(0,BY,0),n=48,smooth=80)
c=math.cos; dirs=[(0,1,.12),(-1,.02,.12),(1,.02,.12),(-.72,.66,.45),(.72,.66,.45),(-.60,-.40,.68),(.60,-.40,.68),(-.5,.5,-.7),(.5,.5,-.7)]
for d in dirs:
    d=V(d).normalized(); r=.20*(1.2 if SMALL else 1); L=.86 if abs(d.z)<.3 else .74
    turned([(-.10,r),(L,.003)],blade,at=V((0,BY,0))+d*R*.96,along=d,n=20,smooth=60)
    if not SMALL: turned([(-.08,r*1.05),(-.05,r*1.32),(.03,r*1.30),(.06,r*1.02)],gold,at=V((0,BY,0))+d*R*.96,along=d,n=24,smooth=50)
turned([(BY-R-.55,.13),(BY-R-.40,.19),(BY-R+.02,.33),(BY-R+.14,.33)],black,n=8,smooth=20); ring(BY-R+.05,.36,.06,gold); ring(BY-R-.55,.19*BIG,.06,gold)
for x in (-.13,.13): ball((x,BY-R-.21,.22),.07,gem,(1,1.7,1))
turned([(-3.1,.12*BIG),(BY-R-.5,.12*BIG)],wood); wrap(-2.90,-1.75,.150*BIG,wood,.14); ring(-1.72,.175*BIG,.05,gold)
turned([(-3.28,.10),(-3.22,.20*BIG),(-3.12,.21*BIG),(-2.96,.13)],gold,n=8,smooth=20)
place(-47,-2.0,0,.02,-.12)
if not GRIPS:                                             # the smallest icons: no grips, so the rest can be bigger
    bpy.context.view_layer.update()
    for o in list(bpy.data.objects):
        if o.parent and o.parent.name in ('sword','axe','star') and max((V(c) for c in o.bound_box),key=lambda c:c.y).y<-.9: bpy.data.objects.remove(o)
    for o in bpy.data.objects:
        if o.parent and o.parent.name in ('sword','axe','star'):
            for v in o.data.vertices: v.co.y=max(v.co.y,-.1)
# a warm light only for the grips, so gold stays gold down there
l=bpy.data.lights.new('l','AREA'); l.size=1.6; l.energy=170; l.color=(1,.95,.78); o=bpy.data.objects.new('l',l); o.location=(-2.5,-4.5,7); sc.collection.objects.link(o); o.rotation_euler=(V((0,-2.4,-2))-o.location).to_track_quat('-Z','Y').to_euler()
if HANDS!=1: top.matrix_world=Matrix.Translation((0,-.12*(HANDS>1),0))@Matrix.Scale(HANDS,4)@top.matrix_world

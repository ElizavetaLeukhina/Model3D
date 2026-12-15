from PyQt5.QtWidgets import QApplication,QWidget
from PyQt5.QtGui import QPainter,QColor,QPolygonF,QPen,QFont
from PyQt5.QtCore import QPointF,Qt
from math import sin,cos,radians
import json,sys
class View(QWidget):
 def paintEvent(self,event):
    p=QPainter(self)
    p.setRenderHint(QPainter.Antialiasing)
    p.fillRect(self.rect(),QColor('#f2f6fa'))
    p.setFont(QFont('DejaVu Sans',16))
    for y in [0,580]:p.fillRect(0,y,1140,60,QColor('#193449'))
    p.setPen(Qt.white)
    p.drawText(25,38,'Проверка сетки   /   surface.obj')
    p.drawText(765,38,'Поворот вокруг X на 52°' if self.angle else 'Вид спереди')
    p.setFont(QFont('DejaVu Sans',14))
    rows=json.load(open('check.json'))
    p.drawText(25,617,'Blender 4.3.2    |    вершины / грани     '+ '     '.join(f'{f}   {v} / {t} '+('!' if e else '✓') for f,v,t,e in rows))
    a=radians(self.angle)
    pts=[];faces=[]
    for line in open('surface.obj'):
        typ,*abc=line.split()
        if typ=='v':
            x,y,z=map(float,abc);y+=239;z+=284
            pts.append((x-316,y*cos(a)-z*sin(a),z*cos(a)+y*sin(a)))
        if typ=='f':faces.append([pts[int(i)-1] for i in abc])
    for tri in sorted(faces,key=lambda t:sum(v[2] for v in t)):
        c=QColor.fromHsl(198,125,max(0,min(255,int(130+sum(v[2] for v in tri)*.82))))
        p.setBrush(c)
        for i in range(2):
            p.setPen(QPen(QColor('#183749') if i else c,.48 if i else 1))
            p.drawPolygon(QPolygonF([QPointF(285+i*570+x*3.4,320-y*3.4) for x,y,z in tri]))
 def mousePressEvent(self,event):
    self.angle=52-self.angle
    self.update()
app=QApplication([])
w=View()
w.angle=0
w.resize(1140,640)
w.show()
if '--save' in sys.argv:
 for w.angle in (0,52):w.grab().save(f'view{w.angle}.png')
else:app.exec_()

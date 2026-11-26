"""Camera/GUI only; segmentation and finger counting execute on the MCU."""
import json,logging,sys,time
from pathlib import Path
import cv2
import numpy as np
from serial.tools import list_ports
from PySide6.QtCore import Qt,QTimer
from PySide6.QtGui import QImage,QPixmap,QFont,QFontDatabase
from PySide6.QtWidgets import QApplication,QWidget,QLabel,QPushButton,QVBoxLayout,QHBoxLayout,QComboBox,QToolButton,QMenu
from board_worker import BoardThread
APP_ROOT=Path(sys.executable).resolve().parent if getattr(sys,'frozen',False) else Path(__file__).resolve().parents[2]
HAND_GUIDE='手放在中央绿框，手腕靠框边'
TIP_MAX_AGE=0.60


class GestureWindow(QWidget):
    def __init__(self):
        super().__init__()
        fid=QFontDatabase.addApplicationFont('C:/Windows/Fonts/msyh.ttc');families=QFontDatabase.applicationFontFamilies(fid)
        if families:self.setFont(QFont(families[0],11))
        self.setWindowTitle('手指计数');self.resize(900,640);self.setMinimumSize(640,480)
        self.worker=None;self.capture=None;self.connected=False;self.busy=False;self.running=False
        self.pixels=None;self.test_roi=None;self.next_send=0;self.kind=37;self.input_mode='rgb565_64'
        self.clear_pending=False;self.last_reply={};self.notice_until=0
        self.fingertips=()
        self.tips_expire_at=0.0
        self.preview_frames=0;self.render_times=[];self.reply_times=[];self.sent_at=0;self.round_trip_ms=[]
        self.setStyleSheet('QWidget{background:#f6f7f9;color:#20252b;} QPushButton,QComboBox,QToolButton{padding:7px 12px;background:white;border:1px solid #d9dde3;border-radius:6px;} QPushButton#start{background:#16754c;color:white;border:0;font-weight:600;} QLabel#connection{color:#66717d;}')
        layout=QVBoxLayout(self);layout.setContentsMargins(18,16,18,12);layout.setSpacing(12)
        top=QHBoxLayout();title=QLabel('手指计数');title.setStyleSheet('font-size:22px;font-weight:600;');top.addWidget(title)
        self.connection=QLabel('连接中');self.connection.setObjectName('connection');top.addWidget(self.connection);top.addStretch()
        self.camera_id=QComboBox();self.camera_id.addItems(['摄像头 0','摄像头 1','摄像头 2']);top.addWidget(self.camera_id)
        self.start=QPushButton('开始');self.start.setObjectName('start');self.start.clicked.connect(self.toggle);top.addWidget(self.start)
        more=QToolButton();more.setText('⋯');more.setToolTip('设备与测试');more.setPopupMode(QToolButton.ToolButtonPopupMode.InstantPopup)
        menu=QMenu(more);menu.addAction('重新连接板卡',self.connect_board);samples=menu.addMenu('保存实测图片')
        for number in range(1,6):
            action=samples.addAction(str(number));action.setShortcut(str(number));action.triggered.connect(lambda checked=False,n=number:self.save_case(n));self.addAction(action)
        more.setMenu(menu);top.addWidget(more);layout.addLayout(top)
        body=QHBoxLayout();body.setSpacing(16)
        self.preview=QLabel('点击“开始”');self.preview.setMinimumSize(460,345);self.preview.setAlignment(Qt.AlignmentFlag.AlignCenter);self.preview.setStyleSheet('background:#e9edf1;border-radius:8px;color:#69737d;');body.addWidget(self.preview,1)
        side=QVBoxLayout();side.addStretch();self.result=QLabel('—');self.result.setAlignment(Qt.AlignmentFlag.AlignCenter);self.result.setMinimumWidth(120);self.result.setStyleSheet('font-size:108px;font-weight:600;');side.addWidget(self.result)
        caption=QLabel('根手指');caption.setAlignment(Qt.AlignmentFlag.AlignCenter);caption.setStyleSheet('color:#66717d;font-size:16px;');side.addWidget(caption);side.addStretch();body.addLayout(side);layout.addLayout(body,1)
        self.status=QLabel(HAND_GUIDE);self.status.setWordWrap(True);layout.addWidget(self.status)
        self.timer=QTimer(self);self.timer.timeout.connect(self.tick);self.timer.start(16);self.connect_board()

    def connect_board(self):
        self.fingertips=()
        if self.worker:self.worker.stop()
        self.worker=None;self.connected=False;self.busy=False;self.connection.setText('连接中')
        ports=sorted(list_ports.comports(),key=lambda p:('WCH' not in p.description,p.device))
        if not ports:self.problem('未找到板卡');return
        self.worker=BoardThread(ports[0].device,('FingerCount4',),timeout=3)
        self.worker.state.connect(self.board_state)
        self.worker.reply.connect(self.reply);self.worker.problem.connect(self.problem);self.worker.start()

    def board_state(self,state):
        self.connection.setText(state)
        if state!='已连接':self.fingertips=()

    def problem(self,message):
        self.fingertips=()
        logging.warning('Board: %s',message);self.connected=False;self.busy=False
        self.connection.setText('未连接');self.result.setText('—');self.status.setText('连接失败，请检查USB并在“⋯”中重连')

    def reply(self,value):
        self.busy=False;self.last_reply=value
        clearing=self.clear_pending
        if self.clear_pending and self.worker:
            self.clear_pending=False;self.busy=self.worker.submit(17)
        if value.get('fw')=='FingerCount4':
            if not self.connected:self.status.setText(HAND_GUIDE)
            self.connected=True;self.connection.setText('已连接');return
        if 'error' in value:self.status.setText('数据异常，请稍候');return
        if value.get('source')!='BOARD_FINGER_CONTOUR':return
        now=time.monotonic();self.reply_times.append(now)
        if self.sent_at:self.round_trip_ms.append((now-self.sent_at)*1000)
        if len(self.reply_times)>600:self.reply_times=self.reply_times[-300:];self.round_trip_ms=self.round_trip_ms[-300:]
        if not self.running or clearing:
            self.result.setText('—')
            return
        digit=value.get('display_digit',-1)
        self.result.setText(str(digit) if 1<=digit<=5 else '—')
        if digit<1:
            self.fingertips=()
        elif value.get('accepted') and value.get('digit')==digit:
            self.fingertips=tuple((px,py) for px,py in value.get('tips',())[:digit] if 0<=px<64 and 0<=py<64)
            self.tips_expire_at=self.sent_at+TIP_MAX_AGE
        if time.monotonic()>=self.notice_until:
            self.status.setText('已识别' if digit>0 else HAND_GUIDE)
        # Results must never repaint an old camera frame or throttle live preview.
        self.next_send=now

    def toggle(self):
        if self.running:
            self.running=False;self.start.setText('开始');self.camera_id.setEnabled(True)
            self.fingertips=()
            if self.capture:self.capture.release();self.capture=None
            self.pixels=None;self.test_roi=None;self.result.setText('—');self.preview.setText('已暂停');self.status.setText(HAND_GUIDE)
            if self.busy:self.clear_pending=True
            elif self.connected:self.busy=self.worker.submit(17)
            return
        if not self.connected:self.status.setText('请先连接板卡');return
        cap=cv2.VideoCapture(self.camera_id.currentIndex(),cv2.CAP_DSHOW)
        if not cap.isOpened():cap.release();self.status.setText('摄像头不可用，请切换编号');return
        cap.set(cv2.CAP_PROP_FRAME_WIDTH,640);cap.set(cv2.CAP_PROP_FRAME_HEIGHT,480)
        self.capture=cap;self.running=True;self.start.setText('暂停');self.camera_id.setEnabled(False);self.next_send=0

    def render(self,frame):
        self.preview_frames+=1;self.render_times.append(time.monotonic())
        if len(self.render_times)>600:self.render_times=self.render_times[-300:]
        rgb=cv2.cvtColor(frame,cv2.COLOR_BGR2RGB);h,w=rgb.shape[:2];image=QImage(rgb.data,w,h,rgb.strides[0],QImage.Format.Format_RGB888).copy()
        self.preview.setPixmap(QPixmap.fromImage(image).scaled(self.preview.size(),Qt.AspectRatioMode.KeepAspectRatio,Qt.TransformationMode.SmoothTransformation))

    def tick(self):
        if not self.running or not self.capture:return
        ok,frame=self.capture.read()
        if not ok:self.pixels=None;self.status.setText('未收到摄像头画面');return
        frame=cv2.flip(frame,1);h,w=frame.shape[:2];side=int(min(h,w)*.70);x=(w-side)//2;y=(h-side)//2
        self.test_roi=frame[y:y+side,x:x+side].copy()
        cv2.rectangle(frame,(x,y),(x+side-1,y+side-1),(65,220,100),2)
        if time.monotonic()<self.tips_expire_at:
            radius=max(4,round(side*.018))
            for px,py in self.fingertips:
                # Map the center of the board pixel into the mirrored camera crop.
                point=(x+int((px+.5)*side/64),y+int((py+.5)*side/64))
                cv2.circle(frame,point,radius+1,(25,65,35),3,cv2.LINE_AA)
                cv2.circle(frame,point,radius,(65,240,105),2,cv2.LINE_AA)
        self.render(frame)
        if self.connected and not self.busy and time.monotonic()>=self.next_send:
            bgr=cv2.resize(self.test_roi,(64,64),interpolation=cv2.INTER_LINEAR).astype(np.uint16)
            packed=((bgr[:,:,2]>>3)<<11)|((bgr[:,:,1]>>2)<<5)|(bgr[:,:,0]>>3)
            self.pixels=packed.astype('<u2').tobytes()
            self.sent_at=time.monotonic();self.busy=self.worker.submit(self.kind,self.pixels)

    def save_case(self,number):
        if not self.running or self.test_roi is None:return
        folder=APP_ROOT/'数据/实测图片';folder.mkdir(parents=True,exist_ok=True);stem=f'{time.time_ns()}-{number}'
        ok,data=cv2.imencode('.png',self.test_roi)
        if not ok:return
        (folder/f'{stem}.png').write_bytes(data.tobytes());(folder/f'{stem}.json').write_text(json.dumps({'expected':number,'mirror':True,'purpose':'local evaluation only; no training','file':stem+'.png'}),encoding='utf-8')
        self.status.setText(f'已保存实测 {number}');self.notice_until=time.monotonic()+1

    def closeEvent(self,event):
        self.timer.stop();self.running=False
        if self.capture:self.capture.release()
        if self.worker:self.worker.stop()
        super().closeEvent(event)

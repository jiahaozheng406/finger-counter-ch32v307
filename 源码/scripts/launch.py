"""Standalone desktop entry; errors and smoke-test results stay in the project."""
import json
import logging
from pathlib import Path
import sys
import time
import traceback

ROOT=Path(sys.executable).resolve().parent if getattr(sys,'frozen',False) else Path(__file__).resolve().parents[2]
DATA=ROOT/'数据'


def main():
    DATA.mkdir(parents=True,exist_ok=True)
    logging.basicConfig(filename=DATA/'运行日志.log',level=logging.INFO,encoding='utf-8',format='%(asctime)s %(levelname)s %(message)s')
    from PySide6.QtCore import QLockFile,QTimer
    from PySide6.QtWidgets import QApplication,QMessageBox
    from counter_window import GestureWindow
    app=QApplication(sys.argv)
    lock=QLockFile(str(DATA/'程序运行.lock'))
    lock.setStaleLockTime(0)
    if not lock.tryLock(0):
        QMessageBox.information(None,'手指计数','程序已经打开，请切换到“手指计数”窗口。')
        return 0
    window=GestureWindow()
    def show_error(exc_type,exc,tb):
        logging.error('Unhandled error',exc_info=(exc_type,exc,tb))
        QMessageBox.critical(window,'运行出错',f'{exc}\n详细记录已保存到项目“数据/运行日志.log”。')
    sys.excepthook=show_error
    window.show()
    logging.info('Application opened; frozen=%s',getattr(sys,'frozen',False))
    if '--performance-test' in sys.argv:
        perf_timer=QTimer(app);started=None;deadline=time.monotonic()+30
        def perf_poll():
            nonlocal started
            if started is None and window.connected:
                window.toggle();started=time.monotonic()
            if (started is not None and time.monotonic()-started>=8) or time.monotonic()>deadline:
                perf_timer.stop();times=window.render_times;replies=window.reply_times
                intervals=sorted((b-a)*1000 for a,b in zip(times,times[1:]))
                report={'packaged':bool(getattr(sys,'frozen',False)),'preview_frames':len(times),'board_responses':len(replies),
                    'preview_fps':(len(times)-1)/(times[-1]-times[0]) if len(times)>1 else 0,
                    'count_updates_per_second':(len(replies)-1)/(replies[-1]-replies[0]) if len(replies)>1 else 0,
                    'preview_interval_p95_ms':intervals[int(.95*(len(intervals)-1))] if intervals else None,
                    'round_trip_mean_ms':sum(window.round_trip_ms)/len(window.round_trip_ms) if window.round_trip_ms else None,
                    'last_board_response':window.last_reply,'passed':len(times)>80 and len(replies)>2}
                (DATA/'性能实测.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
                window.grab().save(str(DATA/'新版界面.png'))
                if '--keep-open' not in sys.argv:window.close();app.exit(0 if report['passed'] else 1)
        perf_timer.timeout.connect(perf_poll);perf_timer.start(100)
    if '--self-test' in sys.argv:
        report={'packaged':bool(getattr(sys,'frozen',False)),'host_inference':False,'passed':False}
        deadline=time.monotonic()+30
        test_timer=QTimer(app);done=False;camera_started=False
        def finish(ok,reason):
            nonlocal done
            if done:return
            done=True;test_timer.stop();report.update(passed=ok,reason=reason)
            (DATA/'启动自检.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
            window.close();app.exit(0 if ok else 1)
        def reply(value):
            if value.get('fw'):report['board']=value
            if value.get('source')=='BOARD_FINGER_CONTOUR':
                report['camera_response']=value
                report['pixel_bytes']=len(window.pixels or b'')
                report['protocol']=window.kind
                window.grab().save(str(DATA/'窗口检查.png'))
                finish(report['pixel_bytes']==8192,'已验证程序启动、串口连接、摄像头取帧和板端应答；未验证真人正确率')
        if window.worker:window.worker.reply.connect(reply)
        def poll():
            nonlocal camera_started
            if window.connected and not camera_started:
                camera_started=True;report['connected']=True;window.toggle()
                if not window.running:finish(False,window.status.text())
            if time.monotonic()>deadline:finish(False,'启动自检超时：'+window.status.text())
        test_timer.timeout.connect(poll);test_timer.start(100)
    result=app.exec()
    lock.unlock();logging.info('Application closed: %s',result)
    return result


if __name__=='__main__':
    try:raise SystemExit(main())
    except Exception:
        DATA.mkdir(parents=True,exist_ok=True)
        (DATA/'启动错误.log').write_text(traceback.format_exc(),encoding='utf-8')
        import ctypes
        ctypes.windll.user32.MessageBoxW(None,str(DATA/'启动错误.log'),'程序启动失败，错误已保存',16)
        raise

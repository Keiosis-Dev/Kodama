package org.twinswitch;
public class test_controller {
 static void check(boolean b){if(!b)throw new AssertionError();}
 static void near(float a,float b){check(Math.abs(a-b)<.0001f);}
 public static void main(String[] args){
  check(ControllerInput.kind(0x45e,"Wireless Controller")==ControllerInput.Kind.XBOX);
  check(ControllerInput.kind(0,"Xbox Series X Controller")==ControllerInput.Kind.XBOX);
  check(ControllerInput.kind(0x54c,"Wireless Controller")==ControllerInput.Kind.PLAYSTATION);
  check(ControllerInput.kind(0,"Joy-Con L")==ControllerInput.Kind.NINTENDO);
  check(ControllerInput.kind(0,"8BitDo")==ControllerInput.Kind.GENERIC);
  check(ControllerInput.kind(0,"Nintendo Switch 2 Pro Controller")==ControllerInput.Kind.NINTENDO);
  check(ControllerInput.kind(0,"Joy-Con 2 (R)")==ControllerInput.Kind.NINTENDO);
  check(ControllerInput.kind(0,"Pro Controller")==ControllerInput.Kind.NINTENDO);
  check(ControllerInput.kind(0x057e,"Wireless Gamepad")==ControllerInput.Kind.NINTENDO);
  check(ControllerInput.priority(ControllerInput.Kind.XBOX)<ControllerInput.priority(ControllerInput.Kind.NINTENDO));
  check(ControllerInput.priority(ControllerInput.Kind.NINTENDO)<ControllerInput.priority(ControllerInput.Kind.GENERIC));
  check(ControllerInput.priority(ControllerInput.Kind.GENERIC)<ControllerInput.priority(ControllerInput.Kind.PLAYSTATION));
  near(ControllerInput.stick(.1f,-1,1,.15f),0);near(ControllerInput.stick(-1,-1,1,.15f),-1);near(ControllerInput.stick(1,-1,1,.15f),1);
  near(ControllerInput.stick(128,0,256,.1f),0);near(ControllerInput.stick(256,0,256,.1f),1);
  near(ControllerInput.stick(Float.NaN,-1,1,.1f),0);near(ControllerInput.stick(1,0,0,.1f),0);
  near(ControllerInput.trigger(-1,-1,1),0);near(ControllerInput.trigger(0,-1,1),.5f);near(ControllerInput.trigger(255,0,255),1);near(ControllerInput.trigger(1,0,0),0);
  check(ControllerInput.face(0,true).equals("A")&&ControllerInput.face(0,false).equals("B"));
  ControllerInput.Slots s=new ControllerInput.Slots();check(s.connect(42)==0&&s.connect(12)==1&&s.connect(42)==0);check(s.connect(13)==2&&s.connect(14)==3&&s.connect(15)==-1);s.disconnect(12);check(s.connect(15)==1&&s.slot(42)==0&&s.count()==4);check(s.slot(-1)==-1);
  System.out.println("PASS controller classification, normalization, layouts and four-player slots");
 }
}

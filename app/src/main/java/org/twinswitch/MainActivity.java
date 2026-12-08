package org.twinswitch;
import android.app.*;import android.Manifest;import android.content.pm.PackageManager;import android.provider.DocumentsContract;import android.hardware.display.DisplayManager;import android.os.*;import android.content.*;import android.database.Cursor;import android.provider.OpenableColumns;import android.net.Uri;import android.view.*;import android.widget.*;import android.hardware.input.InputManager;import android.graphics.Color;import java.util.*;
public class MainActivity extends Activity implements InputManager.InputDeviceListener, DisplayManager.DisplayListener {
 static {System.loadLibrary("twinswitch");} native boolean cpuTest(); native String gpuProbe(String cachePath); native boolean textureTest(); native boolean shaderTest(); native String bootDiagnostic();
 DisplayManager displays; Presentation external; TextView displayStatus; boolean dockEnabled; int gold; LinearLayout root; GridView library; EditText librarySearch; LibraryIndex libraryIndex; GameGridAdapter gridAdapter; boolean reverseLibrary; TextView devices,status; Spinner profile; InputManager manager; float dead=.15f; boolean xboxLayout=true;
 TextView storageStatus,micStatus; MicDiagnostic activeMic; AudioOutputDiagnostic activeAudio; TextView audioStatus; boolean foreground; boolean roomTesting; TextView roomStatus; final Map<String,String> folderGames=new TreeMap<>(); int scanGeneration; LocalGameStore gameStore; String cachedFolder="", pendingSaveGame; boolean saveBusy; PlayerProfiles players; String pendingSaveProfile; TextView playerStatus, homePlayerStatus; TextView libraryCount; TextView memoryStatus;
 final Map<Integer,Set<Integer>> pressed=new HashMap<>();
 final ControllerInput.Slots controllerSlots=new ControllerInput.Slots(); boolean controllerDiagnostics; final Set<Integer> knownPads=new HashSet<>();
 FrameLayout screen; ScrollView settingsScroll; LinearLayout homeRoot; ImageView startupLogo;
 boolean packageTesting; Thread executableWorker; TextView executableStatus;
 final java.util.concurrent.ThreadPoolExecutor artworkWorker=new java.util.concurrent.ThreadPoolExecutor(1,1,0L,java.util.concurrent.TimeUnit.MILLISECONDS,new java.util.concurrent.ArrayBlockingQueue<>(12));
 final android.util.LruCache<String,CardArtwork> artworkCache=new android.util.LruCache<>(24);
 int artworkGeneration;
 static final class CardArtwork {final String title;final android.graphics.Bitmap bitmap;CardArtwork(String title,android.graphics.Bitmap bitmap){this.title=title;this.bitmap=bitmap;}}
 void stopArtwork(boolean clear){artworkGeneration++;artworkWorker.getQueue().clear();if(clear)artworkCache.evictAll();}
 void loadArtwork(LibraryIndex.Entry e,FrameLayout cover,TextView name){
  if(!e.format.equals("NRO"))return;
  CardArtwork cached=artworkCache.get(e.id);if(cached!=null){applyArtwork(cached,cover,name);return;}
  if(!foreground||settingsOpen||startupLogo!=null||executableWorker!=null||artworkWorker.isShutdown())return;
  final int generation=artworkGeneration;
  try{artworkWorker.execute(()->{
   CardArtwork result=new CardArtwork("",null);
   try(android.os.ParcelFileDescriptor fd=getContentResolver().openFileDescriptor(Uri.parse(e.id),"r")){
    if(fd==null)throw new java.io.IOException("File unavailable");
    // A duplicate descriptor gives the stream its own close ownership.
    try(java.io.FileInputStream in=new android.os.ParcelFileDescriptor.AutoCloseInputStream(android.os.ParcelFileDescriptor.dup(fd.getFileDescriptor()))){
     java.nio.channels.FileChannel channel=in.getChannel();
     NroArtwork art=NroArtwork.read((offset,count)->{channel.position(offset);byte[] data=new byte[count];java.nio.ByteBuffer b=java.nio.ByteBuffer.wrap(data);while(b.hasRemaining()){if(Thread.currentThread().isInterrupted()||channel.read(b)<=0)throw new java.io.EOFException();}return data;},fd.getStatSize());
     android.graphics.Bitmap bitmap=null;
     if(art.jpeg!=null){android.graphics.BitmapFactory.Options options=new android.graphics.BitmapFactory.Options();options.inJustDecodeBounds=true;android.graphics.BitmapFactory.decodeByteArray(art.jpeg,0,art.jpeg.length,options);if(options.outWidth>0&&options.outHeight>0&&options.outWidth<=1024&&options.outHeight<=1024){options.inJustDecodeBounds=false;options.inSampleSize=1;while(Math.max(options.outWidth,options.outHeight)/options.inSampleSize>256)options.inSampleSize*=2;bitmap=android.graphics.BitmapFactory.decodeByteArray(art.jpeg,0,art.jpeg.length,options);}}
     result=new CardArtwork(art.title,bitmap);
    }
   }catch(java.io.IOException|RuntimeException ignored){}
   final CardArtwork done=result;runOnUiThread(()->{if(isDestroyed()||generation!=artworkGeneration)return;artworkCache.put(e.id,done);if(e.id.equals(cover.getTag()))applyArtwork(done,cover,name);});
  });}catch(java.util.concurrent.RejectedExecutionException ignored){}
 }
 void applyArtwork(CardArtwork art,FrameLayout cover,TextView name){ImageView image=(ImageView)cover.getChildAt(1);image.setImageBitmap(art.bitmap);image.setVisibility(art.bitmap==null?View.GONE:View.VISIBLE);cover.getChildAt(0).setVisibility(art.bitmap==null?View.VISIBLE:View.GONE);if(!art.title.isEmpty())name.setText(art.title);}
 boolean settingsOpen; final Handler startupHandler=new Handler(Looper.getMainLooper());
 final Runnable finishStartup=()->{if(startupLogo!=null){screen.removeView(startupLogo);startupLogo=null;showSettings(settingsOpen);}};
 int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
 void showSettings(boolean open){settingsOpen=open;if(startupLogo!=null)return;homeRoot.setVisibility(open?View.GONE:View.VISIBLE);settingsScroll.setVisibility(open?View.VISIBLE:View.GONE);if(open){stopArtwork(false);settingsScroll.scrollTo(0,0);}else if(gridAdapter!=null)gridAdapter.notifyDataSetChanged();}
 void showStartup(){startupLogo=new ImageView(this);startupLogo.setImageResource(R.drawable.kodama_startup);startupLogo.setScaleType(ImageView.ScaleType.FIT_CENTER);startupLogo.setBackgroundColor(Color.BLACK);startupLogo.setContentDescription("Kodama");startupLogo.setClickable(true);homeRoot.setVisibility(View.GONE);settingsScroll.setVisibility(View.GONE);screen.addView(startupLogo,new FrameLayout.LayoutParams(-1,-1));startupLogo.postOnAnimation(()->{if(startupLogo!=null&&!isDestroyed())startupHandler.postDelayed(finishStartup,1100);});}
 @Override protected void onSaveInstanceState(Bundle out){out.putBoolean("settingsOpen",settingsOpen);if(library!=null){out.putString("libraryQuery",librarySearch.getText().toString());out.putInt("libraryPosition",library.getFirstVisiblePosition());}out.putString("pendingSaveGame",pendingSaveGame);out.putString("pendingSaveProfile",pendingSaveProfile);super.onSaveInstanceState(out);}
 @Override public void onBackPressed(){if(startupLogo!=null){startupHandler.removeCallbacks(finishStartup);finishStartup.run();return;}if(settingsOpen){showSettings(false);return;}super.onBackPressed();}
 @Override public void onCreate(Bundle b){super.onCreate(b);java.io.File dataRoot=new java.io.File(getFilesDir(),"game-data");gameStore=new LocalGameStore(dataRoot);try{players=new PlayerProfiles(dataRoot);}catch(java.io.IOException e){new AlertDialog.Builder(this).setTitle("Profile storage unavailable").setMessage("Kodama could not read player profiles. Existing saves have been retained. "+e.getMessage()).setCancelable(false).setPositiveButton("Close",(d,w)->finish()).show();return;}pendingSaveGame=b==null?null:b.getString("pendingSaveGame");pendingSaveProfile=b==null?null:b.getString("pendingSaveProfile");if(pendingSaveProfile==null||!players.list().containsKey(pendingSaveProfile)){pendingSaveGame=null;pendingSaveProfile=null;}gold=getPreferences(0).getInt("gold",0xffd4af37);
 screen=new FrameLayout(this);screen.setBackgroundColor(Color.BLACK);screen.setFitsSystemWindows(true);
 settingsScroll=new ScrollView(this);settingsScroll.setFillViewport(true);
 homeRoot=new LinearLayout(this);homeRoot.setOrientation(1);homeRoot.setPadding(dp(16),dp(16),dp(16),dp(16));homeRoot.setBackgroundColor(Color.BLACK);
 root=new LinearLayout(this);root.setOrientation(1);root.setPadding(dp(16),dp(16),dp(16),dp(16));root.setBackgroundColor(Color.BLACK);settingsScroll.addView(root);
 screen.addView(homeRoot,new FrameLayout.LayoutParams(-1,-1));screen.addView(settingsScroll,new FrameLayout.LayoutParams(-1,-1));
 settingsOpen=b!=null&&b.getBoolean("settingsOpen",false);showSettings(settingsOpen);setContentView(screen);
 TextView title=label("Kodama");title.setTextSize(26);title.setGravity(Gravity.CENTER);button("Back to library",()->showSettings(false));playerStatus=label("");button("Player profiles",this::choosePlayer);label("Experimental foundation — commercial games cannot run yet.");
 button("Gold theme",()->{String[] names={"Metallic Gold","Royal Gold","Antique Gold","Champagne Gold","Rose Gold","Dark Gold"};int[] colors={0xffd4af37,0xffffd700,0xffb9975b,0xfff7e7ce,0xffb76e79,0xff996515};new AlertDialog.Builder(this).setTitle("Gold theme").setItems(names,(d,i)->{getPreferences(0).edit().putInt("gold",colors[i]).apply();recreate();}).show();});
 String[] hardwareModes={"Automatic device detection","Galaxy S26 Ultra (priority target)","Other Android ARM64 (compatibility)"};
 String model=Build.MODEL.toUpperCase(Locale.ROOT);
 boolean primary=Build.MANUFACTURER.equalsIgnoreCase("Samsung")&&(model.startsWith("SM-S948")||model.contains("S26 ULTRA"));
 label("Device: "+Build.MANUFACTURER+" "+Build.MODEL+" / Android "+Build.VERSION.RELEASE);
 memoryStatus=label("");refreshMemory();button("Recheck available game memory",this::refreshMemory);
 TextView hardwareStatus=label("");Spinner hardware=new Spinner(this);hardware.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,hardwareModes));root.addView(hardware);
 hardware.setSelection(Math.max(0,Math.min(2,getPreferences(0).getInt("hardwareMode",0))));
 hardware.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){public void onNothingSelected(AdapterView<?> p){}public void onItemSelected(AdapterView<?> p,View v,int position,long id){getPreferences(0).edit().putInt("hardwareMode",position).apply();boolean tuned=position==1||(position==0&&primary);hardwareStatus.setText("Selected target: "+(tuned?"Galaxy S26 Ultra":"General ARM64")+" — profile preference only; engine tuning pending.");}});
 Switch smart=new Switch(this);smart.setTextColor(gold);smart.setText("Smart compatibility (automatic profile planning)");smart.setChecked(getPreferences(0).getBoolean("smartCompatibility",true));root.addView(smart);
 smart.setOnCheckedChangeListener((v,c)->getPreferences(0).edit().putBoolean("smartCompatibility",c).apply());
 button("Run device compatibility check",this::buttonProbe);
 label("Includes built-in executable and package tests. No game files required.");
 button("Test persistent guest save",this::testBundledSave);
 button("Test standalone NRO / NSO executable",()->{Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT);i.setType("*/*");i.addCategory(Intent.CATEGORY_OPENABLE);i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);startActivityForResult(i,4);});
 executableStatus=label("Experimental interpreter test only. No game packages or graphics.");
 button("Test texture memory layout",()->new AlertDialog.Builder(this).setTitle("CPU texture diagnostic").setMessage(textureTest()?"Synthetic 2D texture conversion passed. No GPU rendering or game tested.":"Texture conversion failed.").setPositiveButton("OK",null).show());
 button("Test shader code generation",()->new AlertDialog.Builder(this).setTitle("CPU shader diagnostic").setMessage(shaderTest()?"Synthetic integer shader IR and SPIR-V emission passed. No GPU shader execution or guest shader translation tested.":"Shader diagnostic failed.").setPositiveButton("OK",null).show());
 label("Driver switching and game execution pending. Only system-driver profiles are currently proposed.");
 profile=new Spinner(this);profile.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"Auto (not implemented)","Switch 1 profile","Switch 2 profile"}));root.addView(profile);
 buildLibraryHome();
 label("Microphone access (optional for games)");micStatus=label("");button("Allow microphone access",()->{if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED)requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},3);else refreshMic();});refreshMic();button("Test microphone (3 seconds)",this::startMicTest);button("Stop microphone test",this::stopMicTest);
 label("Stereo audio output (experimental)");audioStatus=label("Play a quiet test tone through the guest audio bridge.");button("Test audio output",this::startAudioTest);button("Stop audio test",this::stopAudioTest);
 label("Multiplayer foundation (local diagnostic only)");roomStatus=label("Tests private peer packet exchange and synchronized input frames on this phone. No external connections.");button("Test private room relay",this::startRoomTest);
 if(b!=null){librarySearch.setText(b.getString("libraryQuery",""));}scanFolder();if(b!=null){library.setSelection(b.getInt("libraryPosition",0));}button("Run ARM64 instruction self-test",()->new AlertDialog.Builder(this).setMessage(cpuTest()?"CPU instruction test passed":"CPU instruction test failed").setPositiveButton("OK",null).show());
 label("Bluetooth / USB controllers (Xbox / Switch priority)");devices=label("");status=label("Enable input testing to inspect buttons and sticks.");Switch testPad=new Switch(this);testPad.setTextColor(gold);testPad.setText("Controller input test (temporarily captures gamepad input)");root.addView(testPad);testPad.setOnCheckedChangeListener((v,c)->{controllerDiagnostics=c;pressed.clear();status.setText(c?"Press a button or move a stick. Turn off test to navigate.":"Controller test disabled.");});Switch layout=new Switch(this);layout.setText("Xbox face-button layout (off = Nintendo)");xboxLayout=getPreferences(0).getBoolean("xboxLayout",true);layout.setChecked(xboxLayout);layout.setOnCheckedChangeListener((v,c)->{xboxLayout=c;getPreferences(0).edit().putBoolean("xboxLayout",c).apply();});root.addView(layout);label("Analog dead zone");SeekBar seek=new SeekBar(this);seek.setMax(40);int savedDead=Math.max(0,Math.min(40,getPreferences(0).getInt("deadZone",15)));dead=savedDead/100f;seek.setProgress(savedDead);seek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){public void onProgressChanged(SeekBar s,int p,boolean u){dead=p/100f;if(u)getPreferences(0).edit().putInt("deadZone",p).apply();}public void onStartTrackingTouch(SeekBar s){}public void onStopTrackingTouch(SeekBar s){getPreferences(0).edit().putInt("deadZone",s.getProgress()).apply();}});root.addView(seek);manager=(InputManager)getSystemService(INPUT_SERVICE);manager.registerInputDeviceListener(this,null);refreshDevices();
 displays=(DisplayManager)getSystemService(DISPLAY_SERVICE); dockEnabled=getPreferences(0).getBoolean("dock",true); Switch dock=new Switch(this);dock.setTextColor(gold);dock.setText("Automatic external display preview");dock.setChecked(dockEnabled);root.addView(dock);displayStatus=label("");dock.setOnCheckedChangeListener((v,c)->{dockEnabled=c;getPreferences(0).edit().putBoolean("dock",c).apply();refreshDisplay();});displays.registerDisplayListener(this,new Handler(Looper.getMainLooper()));refreshDisplay();if(b==null)showStartup();}
 void refreshPlayerLabels(){String label="Active player: "+players.activeName();if(playerStatus!=null)playerStatus.setText(label);if(homePlayerStatus!=null)homePlayerStatus.setText(label);}
 boolean profileBusy(){return saveBusy||pendingSaveGame!=null||executableWorker!=null||roomTesting;}
 void choosePlayer(){
  if(profileBusy()){Toast.makeText(this,"Finish the current operation before switching players",Toast.LENGTH_SHORT).show();return;}
  Map<String,String> entries=players.list();ArrayList<String> ids=new ArrayList<>(entries.keySet());String[] labels=new String[ids.size()];for(int i=0;i<ids.size();i++)labels[i]=entries.get(ids.get(i))+(ids.get(i).equals(players.activeId())?" (active)":"");
  new AlertDialog.Builder(this).setTitle("Local player profiles").setItems(labels,(d,i)->{if(profileBusy())return;try{players.select(ids.get(i));refreshPlayerLabels();refreshLibrary();}catch(java.io.IOException e){Toast.makeText(this,e.getMessage(),Toast.LENGTH_LONG).show();}}).setNegativeButton("Cancel",null).setPositiveButton("Create player",(d,w)->createPlayer()).show();
 }
 void createPlayer(){
  if(profileBusy())return;EditText name=new EditText(this);name.setSingleLine(true);name.setHint("Player name");name.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(32)});
  AlertDialog dialog=new AlertDialog.Builder(this).setTitle("Create local player").setMessage("Separate experimental saves and backups. No online account or password yet.").setView(name).setNegativeButton("Cancel",null).setPositiveButton("Create",null).create();dialog.setOnShowListener(d->dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{if(profileBusy())return;try{players.create(name.getText().toString());refreshPlayerLabels();refreshLibrary();dialog.dismiss();}catch(java.io.IOException e){name.setError(e.getMessage());}}));dialog.show();
 }
 void testBundledSave(){
  if(executableWorker!=null)return;
  stopArtwork(false);final LocalGameStore saveStore=players.activeStore();executableStatus.setText("Testing persistent guest save…");
  executableWorker=new Thread(()->{String result;try(java.io.InputStream in=getAssets().open("diagnostics/kodama_save_test.nro")){
   byte[] bytes=ExecutableDiagnostic.readBounded(in);
   result=saveStore.runGuestSave("kodama-bundled-save-test",bytes,ExecutableDiagnostic::runWithSave);
  }catch(java.io.IOException|RuntimeException|LinkageError e){result="Save diagnostic failed: "+e.getMessage();}
  final String report=result;runOnUiThread(()->{executableWorker=null;if(isFinishing()||isDestroyed())return;if(gridAdapter!=null&&!settingsOpen)gridAdapter.notifyDataSetChanged();executableStatus.setText(report);if(foreground)new AlertDialog.Builder(this).setTitle("Persistent save diagnostic").setMessage(report+"\n\nThe counter (X0, hexadecimal) should increase by one on each successful run, even after restarting Kodama. This is a private test service, not a retail game save.").setPositiveButton("OK",null).show();});},"Kodama-save-test");executableWorker.start();
 }
 void startRoomTest(){
  if(!foreground||roomTesting)return;roomTesting=true;roomStatus.setText("Testing guest packet relay…");
  new Thread(()->{String report;try{GuestRoomDiagnostic.roundTrip();GuestRoomDiagnostic.synchronize();report="Guest packet relay and four-peer input synchronization passed (synthetic data).";}catch(java.io.IOException|RuntimeException e){report="Local room test failed: "+e.getClass().getSimpleName();}final String result=report;runOnUiThread(()->{roomTesting=false;if(!isDestroyed()&&!isFinishing())roomStatus.setText(result);});},"Kodama-room-test").start();
 }
 static final java.util.concurrent.atomic.AtomicBoolean gpuTesting=new java.util.concurrent.atomic.AtomicBoolean();
 MemoryBudget.Plan memoryPlan(){
  try{ActivityManager am=(ActivityManager)getSystemService(ACTIVITY_SERVICE);if(am!=null){ActivityManager.MemoryInfo info=new ActivityManager.MemoryInfo();am.getMemoryInfo(info);return MemoryBudget.assess(info.totalMem,info.availMem,info.threshold,info.lowMemory);}}catch(RuntimeException ignored){}
  return MemoryBudget.assess(0,0,0,true);
 }
 void refreshMemory(){if(memoryStatus!=null)memoryStatus.setText(memoryPlan().description());}
 @Override public void onTrimMemory(int level){super.onTrimMemory(level);if(level>=android.content.ComponentCallbacks2.TRIM_MEMORY_RUNNING_LOW)stopArtwork(true);refreshMemory();}
 String appVersion(){try{return getPackageManager().getPackageInfo(getPackageName(),0).versionName;}catch(PackageManager.NameNotFoundException e){return "unknown";}}
 void buttonProbe(){
  if(!gpuTesting.compareAndSet(false,true)){Toast.makeText(this,"GPU diagnostic already running",Toast.LENGTH_SHORT).show();return;}
  new Thread(()->{String report;try{report="Kodama "+appVersion()+"\nDevice: "+Build.MANUFACTURER+" "+Build.MODEL+"\nAndroid: "+Build.VERSION.RELEASE+"\n\n"+memoryPlan().description()+"\n\n"+bootDiagnostic()+"\n\n"+BundledDiagnostics.run(path->getAssets().open(path),ExecutableDiagnostic::runNative);
 try{report+="\n\n"+gpuProbe(new java.io.File(getCacheDir(),"kodama-diagnostic-v1.pipeline").getAbsolutePath());}catch(RuntimeException|LinkageError e){report+="\n\nGPU probe failed: "+e.getClass().getSimpleName();}}catch(RuntimeException|LinkageError e){report="Device check failed: "+e.getClass().getSimpleName();}finally{gpuTesting.set(false);}final String result=report;runOnUiThread(()->{if(!isFinishing()&&!isDestroyed())new AlertDialog.Builder(this).setTitle("Device compatibility check").setMessage(result+"\nBuilt-in CPU and GPU diagnostics only; no commercial games tested.").setNeutralButton("Copy report",(d,w)->{android.content.ClipboardManager clipboard=(android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);clipboard.setPrimaryClip(ClipData.newPlainText("Kodama diagnostics",result));}).setPositiveButton("OK",null).show();});}).start();
 }
 TextView label(String s){TextView t=new TextView(this);t.setText(s);t.setTextColor(gold);t.setTextSize(16);t.setPadding(0,12,0,12);root.addView(t);return t;} void button(String s,Runnable r){Button b=new Button(this);b.setText(s);b.setTextColor(gold);b.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xff171717));b.setOnClickListener(v->r.run());root.addView(b);}
 boolean pad(int s){return (s&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD||(s&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK;}
 boolean isController(InputDevice d){return d!=null&&!d.isVirtual()&&pad(d.getSources());}
 void refreshDevices(){
  if(devices==null)return;ArrayList<InputDevice> found=new ArrayList<>();Set<Integer> present=new HashSet<>();
  for(int id:InputDevice.getDeviceIds()){InputDevice d=InputDevice.getDevice(id);if(isController(d)){found.add(d);present.add(id);}}
  for(int id:knownPads)if(!present.contains(id)){controllerSlots.disconnect(id);pressed.remove(id);}
  knownPads.clear();knownPads.addAll(present);
  // Xbox then Nintendo get first available slots; never displace an active player.
  found.sort(Comparator.comparingInt((InputDevice d)->ControllerInput.priority(ControllerInput.kind(d.getVendorId(),d.getName()))).thenComparingInt(InputDevice::getId));
  StringBuilder s=new StringBuilder();for(InputDevice d:found){int slot=controllerSlots.connect(d.getId());s.append(slot<0?"Unassigned":"Player "+(slot+1)).append(": ").append(d.getName()).append(" [").append(ControllerInput.kind(d.getVendorId(),d.getName())).append("]\n");}
  devices.setText(s.length()==0?"No controller detected. Pair in Android Bluetooth settings or connect USB.":s.toString());
 }
 public void onInputDeviceAdded(int id){refreshDevices();}public void onInputDeviceRemoved(int id){pressed.remove(id);controllerSlots.disconnect(id);refreshDevices();}public void onInputDeviceChanged(int id){pressed.remove(id);refreshDevices();}
 String mapped(int k){switch(k){case KeyEvent.KEYCODE_BUTTON_A:return ControllerInput.face(0,xboxLayout);case KeyEvent.KEYCODE_BUTTON_B:return ControllerInput.face(1,xboxLayout);case KeyEvent.KEYCODE_BUTTON_X:return ControllerInput.face(2,xboxLayout);case KeyEvent.KEYCODE_BUTTON_Y:return ControllerInput.face(3,xboxLayout);default:return KeyEvent.keyCodeToString(k);}}
 boolean testController(InputEvent e){return foreground&&settingsOpen&&controllerDiagnostics&&startupLogo==null&&isController(e.getDevice())&&controllerSlots.slot(e.getDeviceId())>=0;}
 @Override public boolean dispatchKeyEvent(KeyEvent e){if(testController(e)&&(KeyEvent.isGamepadButton(e.getKeyCode())||(e.getKeyCode()>=KeyEvent.KEYCODE_DPAD_UP&&e.getKeyCode()<=KeyEvent.KEYCODE_DPAD_CENTER))){Set<Integer> keys=pressed.computeIfAbsent(e.getDeviceId(),k->new HashSet<>());if(e.getAction()==KeyEvent.ACTION_DOWN)keys.add(e.getKeyCode());else if(e.getAction()==KeyEvent.ACTION_UP)keys.remove(e.getKeyCode());ArrayList<String> names=new ArrayList<>();for(int k:keys)names.add(mapped(k));status.setText("Player "+(controllerSlots.slot(e.getDeviceId())+1)+" buttons: "+names);return true;}return super.dispatchKeyEvent(e);}
 InputDevice.MotionRange range(MotionEvent e,int a){return e.getDevice().getMotionRange(a,e.getSource());}
 float axis(MotionEvent e,int a){InputDevice.MotionRange r=range(e,a);if(r==null)return 0;float half=(r.getMax()-r.getMin())/2f;float dz=half>0?Math.max(dead,r.getFlat()/half):dead;return ControllerInput.stick(e.getAxisValue(a),r.getMin(),r.getMax(),dz);}
 float trigger(MotionEvent e,int a){InputDevice.MotionRange r=range(e,a);return r==null?0:ControllerInput.trigger(e.getAxisValue(a),r.getMin(),r.getMax());}
 @Override public boolean dispatchGenericMotionEvent(MotionEvent e){if(testController(e)&&pad(e.getSource())&&e.getAction()==MotionEvent.ACTION_MOVE){boolean zr=range(e,MotionEvent.AXIS_Z)!=null&&range(e,MotionEvent.AXIS_RZ)!=null;int rx=zr?MotionEvent.AXIS_Z:MotionEvent.AXIS_RX,ry=zr?MotionEvent.AXIS_RZ:MotionEvent.AXIS_RY;status.setText(String.format(Locale.US,"Player %d\nLeft %.2f / %.2f\nRight %.2f / %.2f\nTriggers %.2f / %.2f\nD-pad %.0f / %.0f",controllerSlots.slot(e.getDeviceId())+1,axis(e,MotionEvent.AXIS_X),axis(e,MotionEvent.AXIS_Y),axis(e,rx),axis(e,ry),Math.max(trigger(e,MotionEvent.AXIS_LTRIGGER),trigger(e,MotionEvent.AXIS_BRAKE)),Math.max(trigger(e,MotionEvent.AXIS_RTRIGGER),trigger(e,MotionEvent.AXIS_GAS)),axis(e,MotionEvent.AXIS_HAT_X),axis(e,MotionEvent.AXIS_HAT_Y)));return true;}return super.dispatchGenericMotionEvent(e);}
 String name(Uri u){try(Cursor c=getContentResolver().query(u,null,null,null,null)){if(c!=null&&c.moveToFirst()){int i=c.getColumnIndex(OpenableColumns.DISPLAY_NAME);if(i>=0&&!c.isNull(i))return c.getString(i);}}catch(Exception ignored){}return u.toString();}
 void add(Uri u){String n=name(u).toLowerCase(Locale.ROOT);if(!GameFilePolicy.supported(n)){Toast.makeText(this,"Unsupported extension",0).show();return;}try{getContentResolver().takePersistableUriPermission(u,Intent.FLAG_GRANT_READ_URI_PERMISSION);Set<String> s=new HashSet<>(getPreferences(0).getStringSet("games",Collections.emptySet()));s.add(u.toString());getPreferences(0).edit().putStringSet("games",s).apply();}catch(Exception e){Toast.makeText(this,"Unable to retain file access",0).show();}}
 @Override protected void onActivityResult(int r,int c,Intent d){super.onActivityResult(r,c,d);if(players==null)return;if(r==5||r==6){String game=pendingSaveGame,owner=pendingSaveProfile;pendingSaveGame=null;pendingSaveProfile=null;if(c==RESULT_OK&&d!=null&&d.getData()!=null&&game!=null&&owner!=null&&players.list().containsKey(owner))transferSave(players.store(owner),game,d.getData(),r==5);return;}if(c!=RESULT_OK||d==null)return;if(r==4&&d.getData()!=null){testExecutable(d.getData());return;}if(r==1){if(d.getClipData()!=null){for(int i=0;i<d.getClipData().getItemCount();i++)add(d.getClipData().getItemAt(i).getUri());}else if(d.getData()!=null)add(d.getData());refreshLibrary();}else if(r==2&&d.getData()!=null){Uri u=d.getData();try{getContentResolver().takePersistableUriPermission(u,Intent.FLAG_GRANT_READ_URI_PERMISSION);String old=getPreferences(0).getString("gameTree","");getPreferences(0).edit().putString("gameTree",u.toString()).apply();if(!old.isEmpty()&&!old.equals(u.toString()))releaseRead(Uri.parse(old));scanFolder();}catch(RuntimeException e){storageStatus.setText("Folder access could not be retained. Please select it again.");}}}
 void releaseRead(Uri u){try{getContentResolver().releasePersistableUriPermission(u,Intent.FLAG_GRANT_READ_URI_PERMISSION);}catch(RuntimeException ignored){}}
 void forgetFolder(){String old=getPreferences(0).getString("gameTree","");getPreferences(0).edit().remove("gameTree").apply();if(!old.isEmpty()){releaseRead(Uri.parse(old));try{gameStore.forgetLibrary(old);}catch(java.io.IOException ignored){}}scanFolder();}
 void scanFolder(){stopArtwork(true);final int generation=++scanGeneration;String saved=getPreferences(0).getString("gameTree","");if(!saved.equals(cachedFolder)){folderGames.clear();cachedFolder=saved;if(!saved.isEmpty())try{folderGames.putAll(gameStore.readLibrary(saved));}catch(java.io.IOException ignored){}}refreshLibrary();if(saved.isEmpty()){storageStatus.setText("No game folder selected. Choose a folder to grant read-only access.");return;}storageStatus.setText("Scanning selected game folder… Cached entries are not yet verified.");Uri tree=Uri.parse(saved);
  new Thread(()->{Map<String,String> found=new TreeMap<>();String report;boolean complete=false;try{ArrayDeque<String> queue=new ArrayDeque<>();Set<String> visited=new HashSet<>();queue.add(DocumentsContract.getTreeDocumentId(tree));int inspected=0;boolean capped=false;String[] columns={DocumentsContract.Document.COLUMN_DOCUMENT_ID,DocumentsContract.Document.COLUMN_DISPLAY_NAME,DocumentsContract.Document.COLUMN_MIME_TYPE};
   scan:while(!queue.isEmpty()){String id=queue.remove();if(!visited.add(id))continue;Uri children=DocumentsContract.buildChildDocumentsUriUsingTree(tree,id);try(Cursor cursor=getContentResolver().query(children,columns,null,null,null)){if(cursor==null)throw new IllegalStateException("Folder unavailable");while(cursor.moveToNext()){if(++inspected>10000){capped=true;break scan;}String child=cursor.getString(0),title=cursor.getString(1),mime=cursor.getString(2);if(child==null)continue;if(DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)){if(!visited.contains(child))queue.add(child);}else if(GameFilePolicy.supported(title)){found.put(DocumentsContract.buildDocumentUriUsingTree(tree,child).toString(),title);if(found.size()>=2000){capped=true;break scan;}}}}}
   complete=!capped;report="Folder access granted • "+found.size()+" game files"+(capped?" (scan limit reached; showing partial results and cached entries)":"");
  }catch(RuntimeException e){found.clear();report="Folder unavailable. Showing cached entries, which may be offline. Check storage and rescan.";}
  final String message=report;final boolean finished=complete;runOnUiThread(()->{if(isFinishing()||isDestroyed()||generation!=scanGeneration)return;if(finished){folderGames.clear();folderGames.putAll(found);try{gameStore.writeLibrary(saved,folderGames);storageStatus.setText(message);}catch(java.io.IOException e){storageStatus.setText(message+" • Unable to save cache");}}else{folderGames.putAll(found);storageStatus.setText(message);}refreshLibrary();});}).start();}
 long reportedSize(Uri uri){try(Cursor c=getContentResolver().query(uri,new String[]{OpenableColumns.SIZE},null,null,null)){if(c!=null&&c.moveToFirst()&&!c.isNull(0))return c.getLong(0);}catch(RuntimeException ignored){}return -1;}
 void inspectPackage(Uri uri){
  if(packageTesting)return;packageTesting=true;
  new Thread(()->{String report;long size=reportedSize(uri);
   try(java.io.InputStream in=getContentResolver().openInputStream(uri)){report=PackageInspector.inspect(in,size);}catch(java.io.IOException|RuntimeException e){report="Inspection stopped: "+e.getMessage();}
   final String result=report;runOnUiThread(()->{packageTesting=false;if(!isFinishing()&&!isDestroyed()&&foreground){AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle("Package inspection").setMessage(result).setPositiveButton("OK",null);if(result.startsWith("PFS0 package metadata parsed")&&result.contains("Standalone executable entries: 1\n"))dialog.setNeutralButton("Test standalone entry",(d,w)->testExecutable(uri,true));dialog.show();}});
  }).start();
 }
 android.graphics.drawable.GradientDrawable libraryShape(int fill,int stroke,int radius){android.graphics.drawable.GradientDrawable d=new android.graphics.drawable.GradientDrawable();d.setColor(fill);d.setCornerRadius(dp(radius));if(stroke!=0)d.setStroke(dp(1),stroke);return d;}
 Button libraryButton(String title,Runnable action){Button b=new Button(this);b.setText(title);b.setAllCaps(false);b.setTextColor(gold);b.setBackground(libraryShape(0xff161616,gold,24));b.setOnClickListener(v->action.run());return b;}
 void selectFolder(){Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);startActivityForResult(i,2);}
 void importGames(){Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT);i.setType("*/*");i.addCategory(Intent.CATEGORY_OPENABLE);i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true);i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);startActivityForResult(i,1);}
 void buildLibraryHome(){
  LinearLayout old=root;root=homeRoot;homeRoot.setPadding(dp(12),dp(12),dp(12),dp(8));
  LinearLayout header=new LinearLayout(this);header.setGravity(Gravity.CENTER_VERTICAL);homeRoot.addView(header,new LinearLayout.LayoutParams(-1,-2));
  TextView title=new TextView(this);title.setText("Kodama");title.setTextSize(26);title.setTextColor(gold);header.addView(title,new LinearLayout.LayoutParams(0,-2,1));
  reverseLibrary=getPreferences(0).getBoolean("libraryReverse",false);Button sort=libraryButton(reverseLibrary?"Z–A":"A–Z",()->{});sort.setOnClickListener(v->{reverseLibrary=!reverseLibrary;sort.setText(reverseLibrary?"Z–A":"A–Z");getPreferences(0).edit().putBoolean("libraryReverse",reverseLibrary).apply();applyLibraryFilter(false);});sort.setContentDescription("Reverse game sorting");header.addView(sort,new LinearLayout.LayoutParams(dp(64),dp(48)));
  Button settings=libraryButton("⚙",()->showSettings(true));settings.setContentDescription("Settings");header.addView(settings,new LinearLayout.LayoutParams(dp(48),dp(48)));
  homePlayerStatus=label("");homePlayerStatus.setOnClickListener(v->choosePlayer());homePlayerStatus.setFocusable(true);refreshPlayerLabels();
  librarySearch=new EditText(this);librarySearch.setSingleLine(true);librarySearch.setTextColor(gold);librarySearch.setHintTextColor(gold);librarySearch.setHint("Search games");librarySearch.setContentDescription("Search games");librarySearch.setPadding(dp(16),0,dp(16),0);librarySearch.setBackground(libraryShape(0xff171717,gold,24));homeRoot.addView(librarySearch,new LinearLayout.LayoutParams(-1,dp(48)));
  libraryCount=label("");storageStatus=label("");
  library=new GridView(this);library.setNumColumns(getResources().getConfiguration().orientation==android.content.res.Configuration.ORIENTATION_PORTRAIT?2:Math.max(2,getResources().getConfiguration().screenWidthDp/180));library.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);library.setVerticalSpacing(dp(10));library.setHorizontalSpacing(dp(10));library.setClipToPadding(false);library.setPadding(0,dp(4),0,dp(8));library.setSelector(libraryShape((gold&0x00ffffff)|0x33000000,gold,14));library.setDrawSelectorOnTop(true);
  gridAdapter=new GameGridAdapter();library.setAdapter(gridAdapter);homeRoot.addView(library,new LinearLayout.LayoutParams(-1,0,1));
  library.setOnItemClickListener((parent,view,pos,id)->{LibraryIndex.Entry e=gridAdapter.getItem(pos);gameMenu(e.id,e.title,e.direct);});library.setOnItemLongClickListener((parent,view,pos,id)->{LibraryIndex.Entry e=gridAdapter.getItem(pos);gameMenu(e.id,e.title,e.direct);return true;});
  librarySearch.addTextChangedListener(new android.text.TextWatcher(){public void beforeTextChanged(CharSequence s,int start,int count,int after){}public void onTextChanged(CharSequence s,int start,int before,int count){applyLibraryFilter(false);}public void afterTextChanged(android.text.Editable e){}});
  LinearLayout footer=new LinearLayout(this);footer.setGravity(Gravity.END|Gravity.CENTER_VERTICAL);homeRoot.addView(footer,new LinearLayout.LayoutParams(-1,-2));footer.addView(libraryButton("Refresh",this::scanFolder));footer.addView(libraryButton("Folder",this::selectFolder));
  root=old;button("Import individual game files",this::importGames);button("Forget game folder",this::forgetFolder);
  homeRoot.setFocusableInTouchMode(true);homeRoot.requestFocus();
 }
 final class GameGridAdapter extends BaseAdapter {
  List<LibraryIndex.Entry> items=Collections.emptyList();LocalGameStore saves;
  public int getCount(){return items.size();} public LibraryIndex.Entry getItem(int pos){return items.get(pos);} public long getItemId(int pos){return pos;}
  public View getView(int pos,View convert,android.view.ViewGroup parent){
   LinearLayout card;if(convert==null){card=new LinearLayout(MainActivity.this);card.setOrientation(1);card.setPadding(dp(8),dp(8),dp(8),dp(8));card.setBackground(libraryShape(0xff131313,gold,14));card.setLayoutParams(new AbsListView.LayoutParams(-1,dp(208)));FrameLayout cover=new FrameLayout(MainActivity.this);cover.setBackground(libraryShape(0xff080808,gold,10));TextView placeholder=new TextView(MainActivity.this);placeholder.setGravity(Gravity.CENTER);placeholder.setTextSize(28);placeholder.setTextColor(gold);cover.addView(placeholder,new FrameLayout.LayoutParams(-1,-1));ImageView artwork=new ImageView(MainActivity.this);artwork.setScaleType(ImageView.ScaleType.FIT_CENTER);artwork.setVisibility(View.GONE);cover.addView(artwork,new FrameLayout.LayoutParams(-1,-1));card.addView(cover,new LinearLayout.LayoutParams(-1,0,1));TextView name=new TextView(MainActivity.this);name.setTextColor(gold);name.setTextSize(14);name.setMaxLines(2);name.setEllipsize(android.text.TextUtils.TruncateAt.END);card.addView(name,new LinearLayout.LayoutParams(-1,dp(42)));TextView note=new TextView(MainActivity.this);note.setTextSize(11);note.setTextColor(gold);card.addView(note,new LinearLayout.LayoutParams(-1,dp(20)));}else card=(LinearLayout)convert;
   LibraryIndex.Entry e=getItem(pos);FrameLayout cover=(FrameLayout)card.getChildAt(0);cover.setTag(e.id);TextView placeholder=(TextView)cover.getChildAt(0);placeholder.setText(e.format);placeholder.setVisibility(View.VISIBLE);ImageView artwork=(ImageView)cover.getChildAt(1);artwork.setImageDrawable(null);artwork.setVisibility(View.GONE);TextView name=(TextView)card.getChildAt(1);name.setText(e.title);loadArtwork(e,cover,name);boolean backup=saves!=null&&saves.hasSave(e.id);((TextView)card.getChildAt(2)).setText(backup?"Backup available":"File registered");card.setContentDescription(e.title+(backup?", backup available":""));return card;
  }
 }
 void applyLibraryFilter(boolean retain){if(libraryIndex==null||gridAdapter==null)return;int old=library.getFirstVisiblePosition();String anchor=retain&&old>=0&&old<gridAdapter.getCount()?gridAdapter.getItem(old).id:null;gridAdapter.items=libraryIndex.search(librarySearch.getText().toString(),reverseLibrary);gridAdapter.saves=players.activeStore();gridAdapter.notifyDataSetChanged();libraryCount.setText(gridAdapter.getCount()+" / "+libraryIndex.size()+" files • gameplay not supported yet");int position=0;if(anchor!=null)for(int i=0;i<gridAdapter.getCount();i++)if(anchor.equals(gridAdapter.getItem(i).id)){position=i;break;}library.setSelection(position);}
 void refreshLibrary(){if(library==null)return;Map<String,String> direct=new HashMap<>();for(String id:getPreferences(0).getStringSet("games",Collections.emptySet()))direct.put(id,name(Uri.parse(id)));libraryIndex=new LibraryIndex(folderGames,direct);applyLibraryFilter(true);}
 void gameMenu(String id,String title,boolean direct){
  boolean executable=title.toLowerCase(Locale.ROOT).endsWith(".nro")||title.toLowerCase(Locale.ROOT).endsWith(".nso");
  ArrayList<String> options=new ArrayList<>(Arrays.asList(executable?"Test executable":"Inspect package","Compatibility information","Save backup options"));if(direct)options.add("Remove imported file");
  new AlertDialog.Builder(this).setTitle(title).setItems(options.toArray(new String[0]),(d,i)->{switch(i){case 0:if(executable)testExecutable(Uri.parse(id));else inspectPackage(Uri.parse(id));break;case 1:new AlertDialog.Builder(this).setMessage(compatibilityDescription(id)).setPositiveButton("OK",null).show();break;case 2:saveMenu(id);break;case 3:Set<String> items=new HashSet<>(getPreferences(0).getStringSet("games",Collections.emptySet()));items.remove(id);getPreferences(0).edit().putStringSet("games",items).apply();releaseRead(Uri.parse(id));refreshLibrary();break;}}).setNegativeButton("Cancel",null).show();
 }
 void saveMenu(String id){
  if(saveBusy||pendingSaveGame!=null)return;
  LocalGameStore saveStore=players.activeStore();boolean present=saveStore.hasSave(id);String detail=present?"Stored backup: "+saveStore.saveSize(id)+" bytes.":"No stored backup.";
  AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle("Save backup • "+players.activeName()).setMessage(detail+"\n\nExperimental opaque backup storage only. No retail Switch save format or in-game saving is implemented. Private guest save testing is separate. Backups are kept per file URI; changing the file location may require reimport. Importing replaces the stored backup, not the game file.").setNegativeButton("Cancel",null).setNeutralButton(present?"Replace backup":"Import backup",(d,w)->chooseSave(id,true));if(present)dialog.setPositiveButton("Export backup",(d,w)->chooseSave(id,false));dialog.show();
 }
 void chooseSave(String id,boolean importing){
  if(saveBusy||pendingSaveGame!=null)return;pendingSaveGame=id;pendingSaveProfile=players.activeId();Intent i=new Intent(importing?Intent.ACTION_OPEN_DOCUMENT:Intent.ACTION_CREATE_DOCUMENT);i.setType(importing?"*/*":"application/octet-stream");i.addCategory(Intent.CATEGORY_OPENABLE);if(!importing)i.putExtra(Intent.EXTRA_TITLE,"Kodama-"+LocalGameStore.key(id).substring(0,12)+".save");try{startActivityForResult(i,importing?5:6);}catch(RuntimeException e){pendingSaveGame=null;pendingSaveProfile=null;Toast.makeText(this,"Document picker unavailable",Toast.LENGTH_SHORT).show();}
 }
 void transferSave(LocalGameStore saveStore,String game,Uri uri,boolean importing){
  if(saveBusy)return;saveBusy=true;new Thread(()->{String report;try{if(importing){try(java.io.InputStream in=getContentResolver().openInputStream(uri)){saveStore.importSave(game,in);}}else{try(java.io.OutputStream out=getContentResolver().openOutputStream(uri,"wt")){saveStore.exportSave(game,out);}}report=importing?"Backup stored. In-game save loading is not implemented.":"Backup exported.";}catch(java.io.IOException|RuntimeException e){report="Backup transfer failed: "+e.getMessage();}final String message=report;runOnUiThread(()->{saveBusy=false;if(isDestroyed()||isFinishing())return;refreshLibrary();Toast.makeText(this,message,Toast.LENGTH_LONG).show();});},"Kodama-save-backup").start();
 }
 void testExecutable(Uri uri){testExecutable(uri,false);}
 void testExecutable(Uri uri,boolean packaged){
  if(executableWorker!=null){Toast.makeText(this,"Executable test already running",Toast.LENGTH_SHORT).show();return;}
  new AlertDialog.Builder(this).setTitle("Executable diagnostic").setMessage("Run read-only, or enable isolated persistent storage for programs using Kodama’s private test save service. This does not support retail Switch saves.").setNegativeButton("Cancel",null).setNeutralButton("Read-only",(d,w)->runExecutable(uri,packaged,false)).setPositiveButton("Test with save",(d,w)->runExecutable(uri,packaged,true)).show();
 }
 void runExecutable(Uri uri,boolean packaged,boolean persistent){
  if(executableWorker!=null)return;
  stopArtwork(false);final LocalGameStore saveStore=players.activeStore();executableStatus.setText("Reading executable…");Toast.makeText(this,"Running bounded interpreter test",Toast.LENGTH_SHORT).show();
  executableWorker=new Thread(()->{
   String result;
   try(java.io.InputStream in=getContentResolver().openInputStream(uri)){
    byte[] bytes=packaged?PackageInspector.readStandalone(in,reportedSize(uri)):ExecutableDiagnostic.readBounded(in);
    result=Thread.currentThread().isInterrupted()?"Cancelled":persistent?saveStore.runGuestSave(uri.toString(),bytes,ExecutableDiagnostic::runWithSave):ExecutableDiagnostic.runNative(bytes);
   }catch(java.io.IOException|RuntimeException|LinkageError e){result="Unable to test file: "+e.getMessage();}
   final String report=result;
   runOnUiThread(()->{executableWorker=null;if(isFinishing()||isDestroyed())return;if(gridAdapter!=null&&!settingsOpen)gridAdapter.notifyDataSetChanged();executableStatus.setText(report);if(foreground)new AlertDialog.Builder(this).setTitle(packaged?"Package executable diagnostic":"Standalone executable diagnostic").setMessage(report+"\n\nInterpreter test only; not a game compatibility result.").setPositiveButton("OK",null).show();});
  },"Kodama-file-boot");executableWorker.start();
 }
 void startAudioTest(){
  if(!foreground||activeAudio!=null||activeMic!=null)return;
  final AudioOutputDiagnostic test=new AudioOutputDiagnostic();activeAudio=test;audioStatus.setText("Testing stereo output…");
  new Thread(()->{String report=test.run();runOnUiThread(()->{if(activeAudio!=test)return;activeAudio=null;if(foreground&&!isFinishing()&&!isDestroyed())audioStatus.setText(report);});},"Kodama-audio-test").start();
 }
 void stopAudioTest(){if(activeAudio!=null){activeAudio.cancel();audioStatus.setText("Stopping audio test…");}}
 void startMicTest(){
  if(!foreground||activeMic!=null||activeAudio!=null)return;
  if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},3);return;}
  final MicDiagnostic test=new MicDiagnostic();activeMic=test;micStatus.setText("Testing microphone for up to 3 seconds… speak to check input.");
  new Thread(()->{String report=test.run();runOnUiThread(()->{if(activeMic!=test)return;activeMic=null;if(foreground&&!isFinishing()&&!isDestroyed())micStatus.setText(report);});},"Kodama-mic-test").start();
 }
 void stopMicTest(){if(activeMic!=null){activeMic.cancel();micStatus.setText("Stopping microphone test…");}}
 void refreshMic(){if(micStatus!=null)micStatus.setText(checkSelfPermission(Manifest.permission.RECORD_AUDIO)==PackageManager.PERMISSION_GRANTED?"Microphone permission granted. Optional capture test available; private guest PCM diagnostic available; game audio pending.":"Microphone permission not granted. Game library works without it.");}
 @Override public void onRequestPermissionsResult(int request,String[] permissions,int[] results){super.onRequestPermissionsResult(request,permissions,results);if(request==3)refreshMic();}
 @Override protected void onResume(){super.onResume();foreground=true;if(players!=null){refreshMic();refreshMemory();if(gridAdapter!=null&&!settingsOpen)gridAdapter.notifyDataSetChanged();}}
 @Override protected void onPause(){foreground=false;stopArtwork(false);pressed.clear();if(executableWorker!=null)executableWorker.interrupt();stopMicTest();stopAudioTest();super.onPause();}
 String compatibilityDescription(String game){
  boolean auto=getPreferences(0).getBoolean("smartCompatibility",true);
  String remembered=getPreferences(0).getString("verifiedProfile:"+game,"");
  StringBuilder out=new StringBuilder("File registered. Game execution is not implemented.\n\n").append(memoryPlan().description()).append("\n\nProposed compatibility order:\n");
  // No custom Vulkan loader exists yet, so never advertise Turnip as available.
  for(String p:CompatibilityPlanner.candidates(auto,false,remembered,CompatibilityPlanner.STOCK))out.append(CompatibilityPlanner.label(p)).append("\n");
  return out.append("\nThese are proposed settings, not tested game configurations.").toString();
 }
 void refreshDisplay(){
  if(displays==null||displayStatus==null)return;
  Display[] targets=displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION);
  Display target=targets.length==0?null:targets[0];
  if(external!=null&&(!dockEnabled||target==null||external.getDisplay().getDisplayId()!=target.getDisplayId())){external.dismiss();external=null;}
  if(target==null){displayStatus.setText("No external presentation display detected. DeX/mirroring may handle output separately.");return;}
  displayStatus.setText("External display: "+target.getName()+" / "+target.getMode().getPhysicalWidth()+" × "+target.getMode().getPhysicalHeight()+(dockEnabled?" — preview enabled":" — preview disabled"));
  if(dockEnabled&&external==null){Presentation p=new Presentation(this,target);TextView t=new TextView(p.getContext());t.setText("KODAMA\nExternal display diagnostic\nGame rendering not implemented");t.setTextColor(gold);t.setBackgroundColor(Color.BLACK);t.setGravity(Gravity.CENTER);t.setTextSize(30);p.setContentView(t);p.getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,WindowManager.LayoutParams.FLAG_FULLSCREEN);try{p.show();external=p;}catch(WindowManager.InvalidDisplayException ex){displayStatus.setText("External display unavailable. Reconnect the adapter.");}}
 }
 public void onDisplayAdded(int id){refreshDisplay();} public void onDisplayRemoved(int id){refreshDisplay();} public void onDisplayChanged(int id){refreshDisplay();}
 @Override protected void onDestroy(){stopArtwork(true);artworkWorker.shutdownNow();startupHandler.removeCallbacks(finishStartup);if(startupLogo!=null){screen.removeView(startupLogo);startupLogo=null;}if(activeMic!=null)activeMic.cancel();if(activeAudio!=null)activeAudio.cancel();if(manager!=null)manager.unregisterInputDeviceListener(this);if(displays!=null)displays.unregisterDisplayListener(this);if(external!=null)external.dismiss();if(executableWorker!=null)executableWorker.interrupt();super.onDestroy();}
}

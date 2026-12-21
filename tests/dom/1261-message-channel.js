function OUT(s) { console.log(s); }
var totalMessages = 800001;
var deliveredMessages = 0;
var channel = new MessageChannel();
channel.port1.onmessage = function () {
  ++deliveredMessages;
  if (deliveredMessages === totalMessages) {
    document.documentElement.setAttribute('data-finished', String(deliveredMessages));
    OUT('finite channel => done ' + deliveredMessages);
    channel.port1.close();
    channel.port2.close();
  } else {
    channel.port2.postMessage(0);
  }
};
OUT('setup MessageChannel => ' + (typeof channel.port1.onmessage === 'function'));
channel.port2.postMessage(0);
